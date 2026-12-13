-- ContextMenu: menu contextual flotante, anclado a un punto de la
-- ventana padre. Soporta submenús jerárquicos al estilo Windows:
-- al posar el mouse sobre un ítem con submenu, se abre otro
-- ContextMenu a la derecha.
--
-- Se cierra por:
--   1. Click fuera del menú (en el release, ver _on_release).
--   2. El cursor sale del menú y no vuelve en 150ms (hover-out).
--   3. Escape.
--   4. Selección de una acción.
--
-- Uso:
--   local CM = require("lib.widgets.contextmenu")
--   local cm = CM.new(srv, parent_window, theme)
--   cm:show(x, y, {
--       { label = "Abrir", on_click = function() ... end },
--       { label = "Abrir con", submenu = {
--           { label = "Geany", on_click = function() ... end },
--       }},
--   })
--
-- Items con header = true son encabezados de seccion: se dibujan
-- en color muted, en mayusculas, y no son seleccionables ni
-- reciben hover. Sirven para que un menu largo se lea como panel
-- independiente con secciones, no como lista plana.

local Window = require("lib.window")
local cairo  = require("lib.cairo")
local pango  = require("lib.pango")
local log    = require("lib.log")
local xcb    = require("lib.xcb")
local anim   = require("lib.anim")

local M = {}

local ContextMenu = {}
ContextMenu.__index = ContextMenu

local ITEM_H  = 26
local PAD_X   = 14
local PAD_Y   = 6
local MIN_W   = 180
local FONT    = "DejaVu Sans 10"
local CHEVRON = "\u{25B8}"     -- ▸
local HOVER_OUT_MS = 150

function M.new(srv, parent_win, theme)
    local self = setmetatable({}, ContextMenu)
    self.srv        = srv
    self.parent_win = parent_win
    self.theme      = theme
    self.win        = nil
    self.items      = {}
    self.hover_idx  = nil
    self.on_close_cb = nil
    self._submenu_cm  = nil
    self._submenu_idx = nil
    self._is_submenu  = false
    self._anchor_rect = nil
    self._pending_close  = false
    self._pending_action = nil
    self._hover_out_timer = nil
    self._saved_interceptor = nil
    self._interceptor_timer = nil
    return self
end

function M.is_available()
    return Window ~= nil
end

function ContextMenu:show(x, y, items, opts)
    opts = opts or {}
    if self.win and not self.win.destroyed then
        self:close()
    end

    self.items = items or {}
    self.hover_idx = nil
    self.on_close_cb = opts.on_close
    self._is_submenu = opts.no_grab and true or false
    self._anchor_rect = opts.anchor_rect

    -- Estilo opcional por consumidor (fuente, alturas, colores).
    -- Defaults = constantes del modulo + theme, asi los
    -- consumidores existentes no cambian. Los consumidores con
    -- identidad visual propia (p.ej. laneter deriva la paleta del
    -- terminal) la pasan aqui.
    local T = self.theme
    self.st_font   = opts.font   or FONT
    self.st_item_h = opts.item_h or ITEM_H
    self.st_pad_x  = opts.pad_x  or PAD_X
    self.st_pad_y  = opts.pad_y  or PAD_Y
    self.st_min_w  = opts.min_w  or MIN_W
    self.c_bg        = opts.bg        or T.bg_card_rgb
    self.c_fg        = opts.fg        or T.fg_rgb
    self.c_muted     = opts.muted     or T.muted_rgb
    self.c_accent    = opts.accent    or T.accent_rgb
    self.c_separator = opts.separator or T.separator_rgb
    self._pending_close  = false
    self._pending_action = nil
    -- hover_out_ms: timeout para cerrar el menú cuando el cursor
    -- sale y no vuelve. Default 150ms (comportamiento previo). 0
    -- desactiva: el menú solo se cierra con click fuera, Esc o
    -- selección. lane-procs lo desactiva porque el drift natural
    -- del puntero lo cerraba sin que el usuario lo pidiera.
    self._hover_out_ms = opts.hover_out_ms or HOVER_OUT_MS
    -- Callback para click fuera del menú. Firma:
    --   on_click_outside(gx, gy, button)
    -- donde gx/gy son coordenadas absolutas de pantalla. Sirve
    -- para que el consumidor (típicamente W.Table) resuelva la
    -- fila bajo el click derecho y reabra el menú apuntando a la
    -- nueva fila, en vez de obligar al usuario a un tercer click.
    self._on_click_outside = opts.on_click_outside

    local max_w = 0
    for _, it in ipairs(self.items) do
        if it.label then
            local w = pango.measure(it.label, self.st_font)
            if w > max_w then max_w = w end
        end
    end
    local w = math.max(self.st_min_w, max_w + self.st_pad_x * 2 + 20)

    local h = self.st_pad_y * 2
    for _, it in ipairs(self.items) do
        if it.sep then h = h + 1 else h = h + self.st_item_h end
    end

    local px, py = math.floor(x), math.floor(y)
    local parent_w = self.parent_win.width
    local parent_h = self.parent_win.height
    if px + w > parent_w - 4 then px = parent_w - w - 4 end
    if py + h > parent_h - 4 then py = parent_h - h - 4 end
    if px < 4 then px = 4 end
    if py < 4 then py = 4 end

    local win
    win = Window.new(self.srv, {
        parent_window = self.parent_win,
        kind          = "child",
        width         = w,
        height        = h,
        x             = px,
        y             = py,
        disable_q_close = true,
        on_draw = function(cr, cw, ch)
            self:_draw(cr, cw, ch)
        end,
        on_mouse = function(mx, my, button)
            self:_on_press(mx, my, button)
        end,
        on_mouse_release = function(mx, my, button)
            self:_on_release(mx, my, button)
        end,
        on_mouse_move = function(mx, my)
            self:_on_mouse_move(mx, my)
        end,
        on_key = function(key)
            self:_on_key(key)
        end,
    })
    self.win = win
    self.win_w = w
    self.win_h = h

    -- Fade-in de entrada (patron de tooltip.lua). reveal=1 por
    -- defecto: sin anim o con opts.no_anim el comportamiento y el
    -- render son identicos a los de antes del fade.
    self.reveal = 1
    self._anim_handle = nil
    if anim.is_ready() and not opts.no_anim then
        self.reveal = 0
        self._anim_handle = anim.tween_custom(
            { damage = function()
                if self.win and not self.win.destroyed then
                    self.win:damage_all()
                end
              end },
            function(e) self.reveal = e end,
            90, anim.EASE.out_quad)
    end

    if not opts.no_grab then
        xcb.grab_pointer(self.win.conn, self.win.id)
        self.win:set_input_focus()
        if self.srv then
            self.srv:block_input(100)
        end
        -- Interceptor en la ventana padre con DELAY 80ms. Sin
        -- delay, el release del click derecho que disparó show()
        -- llega al parent y el interceptor cierra el menú antes
        -- de que el usuario lo vea.
        if self.parent_win and self.srv then
            local my_self = self
            self._interceptor_timer = self.srv:add_timeout(80, function()
                my_self._interceptor_timer = nil
                if not my_self.win then return end
                if not my_self.parent_win then return end
                my_self._saved_interceptor =
                    my_self.parent_win._click_interceptor
                my_self.parent_win._click_interceptor =
                    function(x, y, button, state)
                        if my_self.win then
                            my_self:close("interceptor")
                        end
                        local saved = my_self._saved_interceptor
                        if saved then
                            return saved(x, y, button, state)
                        end
                        return true
                    end
            end)
        end
    end
end

function ContextMenu:close(reason)
    if not self.win then return end
    require("lib.log").info("cm-close", "close() reason=%s",
        tostring(reason or "?"))
    if self._interceptor_timer then
        self._interceptor_timer:cancel()
        self._interceptor_timer = nil
    end
    if self._hover_out_timer then
        self._hover_out_timer:cancel()
        self._hover_out_timer = nil
    end
    if self._anim_handle then
        pcall(self._anim_handle.cancel, self._anim_handle)
        self._anim_handle = nil
    end
    if self._submenu_cm then
        self._submenu_cm:close()
        self._submenu_cm = nil
        self._submenu_idx = nil
    end
    local w = self.win
    local conn = w.conn
    self.win = nil
    if not self._is_submenu then
        xcb.ungrab_pointer(conn)
        if self.srv then
            self.srv:block_input(150)
        end
        -- Restaurar el interceptor previo, si lo había.
        if self.parent_win then
            self.parent_win._click_interceptor = self._saved_interceptor
            self._saved_interceptor = nil
        end
    end
    if not w.destroyed then
        w:close("context menu cerrado")
    end
    if self.on_close_cb then self.on_close_cb() end
end

function ContextMenu:is_open()
    return self.win ~= nil and not self.win.destroyed
end

-- ============================================================
-- Submenús
-- ============================================================

function ContextMenu:_open_submenu_for(idx, item_global_y)
    if self._submenu_cm then
        self._submenu_cm:close()
        self._submenu_cm = nil
        self._submenu_idx = nil
    end
    local it = self.items[idx]
    if not it or not it.submenu then return end

    local gx = self.win.x + self.win.width - 2
    local gy = item_global_y - self.st_pad_y
    if gy < 4 then gy = 4 end

    local cm = M.new(self.srv, self.parent_win, self.theme)
    -- El submenu hereda el estilo del padre para verse consistente.
    cm:show(gx, gy, it.submenu, {
        no_grab    = true,
        font       = self.st_font,
        item_h     = self.st_item_h,
        pad_x      = self.st_pad_x,
        pad_y      = self.st_pad_y,
        min_w      = self.st_min_w,
        bg         = self.c_bg,
        fg         = self.c_fg,
        muted      = self.c_muted,
        accent     = self.c_accent,
        separator  = self.c_separator,
    })
    self._submenu_cm = cm
    self._submenu_idx = idx
end

function ContextMenu:_close_submenu()
    if self._submenu_cm then
        self._submenu_cm:close()
        self._submenu_cm = nil
        self._submenu_idx = nil
    end
end

-- ============================================================
-- Draw
-- ============================================================

function ContextMenu:_draw(cr, w, h)
    local rev = self.reveal or 1
    local br, bg, bb = self.c_bg[1], self.c_bg[2], self.c_bg[3]
    cairo.set_rgba(cr, br, bg, bb, rev)
    cairo.paint(cr)

    local sr, sg, sb = self.c_separator[1],
        self.c_separator[2], self.c_separator[3]
    cairo.set_rgba(cr, sr, sg, sb, rev)
    cairo.set_line_width(cr, 1)
    cairo.rectangle(cr, 0.5, 0.5, w - 1, h - 1)
    cairo.stroke(cr)

    local y = self.st_pad_y
    for i, it in ipairs(self.items) do
        if it.sep then
            cairo.set_rgba(cr, sr, sg, sb, rev)
            cairo.rectangle(cr, self.st_pad_x, y,
                w - self.st_pad_x * 2, 1)
            cairo.fill(cr)
            y = y + 1
        elseif it.header then
            -- Encabezado de seccion: muted, mayusculas, pegado
            -- arriba de su bloque. Nunca es interactivo.
            local hr, hg, hb = self.c_muted[1],
                self.c_muted[2], self.c_muted[3]
            local _, th = pango.measure(it.label, self.st_font)
            local ty = y + (self.st_item_h - th) / 2
            pango.draw_text(cr, self.st_pad_x, ty,
                tostring(it.label):upper(), self.st_font,
                { r = hr, g = hg, b = hb, a = rev })
            y = y + self.st_item_h
        else
            local is_hover = (self.hover_idx == i)
            local is_enabled = it.enabled ~= false

            if is_hover and is_enabled then
                local ar, ag, ab = self.c_accent[1],
                    self.c_accent[2], self.c_accent[3]
                cairo.set_rgba(cr, ar, ag, ab, 0.25 * rev)
                cairo.rectangle(cr, 4, y, w - 8, self.st_item_h)
                cairo.fill(cr)
            end

            local color
            if not is_enabled then
                color = self.c_muted
            elseif it.color then
                color = it.color
            else
                color = self.c_fg
            end
            local tr, tg, tb = color[1], color[2], color[3]
            local _, th = pango.measure(it.label, self.st_font)
            local ty = y + (self.st_item_h - th) / 2
            pango.draw_text(cr, self.st_pad_x, ty, it.label,
                self.st_font, { r = tr, g = tg, b = tb, a = rev })

            if it.submenu then
                local chev_w = pango.measure(CHEVRON, self.st_font)
                local cx = w - self.st_pad_x / 2 - chev_w
                local cc = is_hover and self.c_accent or self.c_muted
                pango.draw_text(cr, cx, ty, CHEVRON, self.st_font,
                    { r = cc[1], g = cc[2], b = cc[3], a = rev })
            end

            y = y + self.st_item_h
        end
    end
end

function ContextMenu:_index_at(my)
    local y = self.st_pad_y
    for i, it in ipairs(self.items) do
        if it.sep then
            y = y + 1
        elseif not it.header then
            if my >= y and my < y + self.st_item_h then
                return i
            end
            y = y + self.st_item_h
        else
            y = y + self.st_item_h
        end
    end
    return nil
end

function ContextMenu:_item_global_y(idx)
    if not self.win then return 0 end
    local y = self.st_pad_y
    for i, it in ipairs(self.items) do
        if i == idx then
            return self.win.y + y
        end
        if it.sep then y = y + 1 else y = y + self.st_item_h end
    end
    return self.win.y + y
end

local function inside(x, y, w, h)
    return x >= 0 and x < w and y >= 0 and y < h
end

-- ============================================================
-- Press / Release
-- ============================================================

function ContextMenu:_on_press(mx, my, button)
    if not self.win then return end
    local w = self.win.width
    local h = self.win.height
    local gx = self.win.x + mx
    local gy = self.win.y + my

    if self._submenu_cm and self._submenu_cm.win then
        local sw = self._submenu_cm.win
        if gx >= sw.x and gx < sw.x + sw.width
           and gy >= sw.y and gy < sw.y + sw.height then
            return self._submenu_cm:_on_press(
                gx - sw.x, gy - sw.y, button)
        end
    end

    if not inside(mx, my, w, h) then
        self._pending_close = true
        -- Si hay callback, notificar con coords globales antes
        -- de cerrar. El consumidor puede reabrir el menú en otra
        -- posición (p.ej. otra fila de tabla).
        if self._on_click_outside then
            local gw = gx
            local gh = gy
            pcall(self._on_click_outside, gw, gh, button)
        end
        return
    end

    if button ~= 1 then return end
    self._pending_action = self:_index_at(my)
end

function ContextMenu:_on_release(mx, my, button)
    if not self.win then return end
    local w = self.win.width
    local h = self.win.height
    local gx = self.win.x + mx
    local gy = self.win.y + my

    if self._submenu_cm and self._submenu_cm.win then
        local sw = self._submenu_cm.win
        if gx >= sw.x and gx < sw.x + sw.width
           and gy >= sw.y and gy < sw.y + sw.height then
            return self._submenu_cm:_on_release(
                gx - sw.x, gy - sw.y, button)
        end
    end

    if self._pending_close then
        self._pending_close = false
        self:close("pending_close")
        return
    end

    if button ~= 1 then return end

    local pending = self._pending_action
    self._pending_action = nil
    if not pending then return end

    local idx = inside(mx, my, w, h) and self:_index_at(my) or nil
    if idx ~= pending then return end

    local it = self.items[idx]
    if not it or it.enabled == false then return end
    if it.submenu then return end

    if it.on_click then
        self:close()
        it.on_click()
    end
end

-- ============================================================
-- Hover-out
-- ============================================================

function ContextMenu:_cancel_hover_out()
    if self._hover_out_timer then
        self._hover_out_timer:cancel()
        self._hover_out_timer = nil
    end
end

function ContextMenu:_schedule_hover_out()
    if self._is_submenu then return end
    if self._hover_out_timer then return end
    if not self.srv then return end
    if not self._hover_out_ms or self._hover_out_ms <= 0 then return end
    self._hover_out_timer = self.srv:add_timeout(self._hover_out_ms, function()
        self._hover_out_timer = nil
        if self.win then
            self:close("hover_out_timer")
        end
    end)
end

function ContextMenu:_on_mouse_move(mx, my)
    if not self.win then return end
    local w = self.win.width
    local h = self.win.height

    local gx = self.win.x + mx
    local gy = self.win.y + my

    local over_sub = false
    if self._submenu_cm and self._submenu_cm.win then
        local sw = self._submenu_cm.win
        if gx >= sw.x and gx < sw.x + sw.width
           and gy >= sw.y and gy < sw.y + sw.height then
            over_sub = true
        end
    end

    if over_sub then
        self:_cancel_hover_out()
        self._submenu_cm:_on_mouse_move(gx - self._submenu_cm.win.x,
            gy - self._submenu_cm.win.y)
        return
    end

    if inside(mx, my, w, h) then
        self:_cancel_hover_out()

        local new_hover = self:_index_at(my)
        local it = new_hover and self.items[new_hover]
        if it and (it.sep or it.header) then new_hover = nil; it = nil end
        if it and it.enabled == false then new_hover = nil; it = nil end

        if new_hover ~= self.hover_idx then
            self.hover_idx = new_hover
            if self.win then
                self.win:damage_all()
                self.win:draw()
            end
        end

        if new_hover ~= self._submenu_idx then
            if it and it.submenu then
                self:_open_submenu_for(
                    new_hover, self:_item_global_y(new_hover))
            else
                self:_close_submenu()
            end
        end
        return
    end

    if self.hover_idx ~= nil then
        self.hover_idx = nil
        if self.win then
            self.win:damage_all()
            self.win:draw()
        end
    end
    self:_schedule_hover_out()
end

function ContextMenu:_on_key(key)
    if not key.pressed then return end
    if key.name == "Escape" then
        self:close()
    end
end

return M
