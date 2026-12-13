-- Tabstrip: barra horizontal de pestañas con scroll, close y "+".
--
-- Fusion de:
--   laneter/src/lib/tabs_bar.lua     (original, "+" fijo)
--   lane-files/tab/tabs_bar.lua      (copia, "+" fijo)
--   y su evolucion a "+" movil (estilo navegador).
--
-- Parametrizable por opts: bar_h, pad_x, gap, close_size, plus_w,
-- wheel_step, font, max_name_chars. Laneter usa los defaults;
-- lane-files pasa bar_h=30, pad_x=12.
--
-- API:
--   Tabstrip.new(theme, callbacks [, opts])
--     callbacks.on_select(id)
--     callbacks.on_close(id)
--     callbacks.on_new()
--   tabstrip:set_tabs(list, active_id)   list = { {id, name}, ... }
--   tabstrip:set_window(win)
--
-- "lib.widgets.tabsbar" (icon+text, compact) es OTRO widget; no
-- tiene relacion con este. Coexisten.

local Area  = require("lib.area")
local cairo = require("lib.cairo")
local pango = require("lib.pango")
local G     = require("lib.helpers.graphics")

local M = {}

-- ── TabButton ───────────────────────────────────────────────
local TabButton = setmetatable({}, { __index = Area })
TabButton.__index = TabButton

function TabButton.new(theme, id, name, on_select, on_close, parent_bar)
    local self = setmetatable(Area.new({}), TabButton)
    self._hover_visual = true
    self.id = id
    self.name = name
    self.theme = theme
    self.on_select = on_select
    self.on_close = on_close
    self.parent_bar = parent_bar
    self.is_active = false
    self.close_hover = false
    -- Constantes heredadas del parent. Un solo lugar de verdad:
    -- los campos del TabsBar, seteados desde opts en TabsBar.new.
    self.pad_x       = parent_bar.pad_x
    self.close_size  = parent_bar.close_size
    self.font        = parent_bar.font
    self.bar_h       = parent_bar.bar_h
    self.max_name_chars = parent_bar.max_name_chars
    self:_recalc_width()
    self.min_h, self.max_h = self.bar_h, self.bar_h
    return self
end

function TabButton:_recalc_width()
    local name = self.name or ""
    if #name > self.max_name_chars then
        name = name:sub(1, self.max_name_chars - 1) .. "\u{2026}"
    end
    self._display_name = name
    local tw = select(1, pango.measure(name, self.font))
    self.tw = tw
    local w = self.pad_x + tw + 8 + self.close_size + self.pad_x
    self.min_w, self.max_w = w, w
end

function TabButton:set_name(name)
    if self.name == name then return end
    self.name = name
    self:_recalc_width()
    self:damage()
end

function TabButton:set_active(v)
    v = v and true or false
    if self.is_active == v then return end
    self.is_active = v
    self:damage()
end

function TabButton:_close_hit(mx)
    local w = self:getWidth()
    local cx = w - self.pad_x - self.close_size
    return mx >= cx
end

function TabButton:on_mouse_move(mx, my)
    local ch = self:_close_hit(mx)
    if ch ~= self.close_hover then
        self.close_hover = ch
        self:damage()
    end
end

function TabButton:draw(cr)
    local x, y = self.x0, self.y0
    local w, h = self:getWidth(), self:getHeight()
    local T = self.theme
    local PAD_X = self.pad_x
    local CLOSE_SIZE = self.close_size
    local FONT = self.font

    if self.is_active then
        local r, g, b = G.hex_to_rgba(T.bg_card or "#282828")
        cairo.set_rgb(cr, r, g, b)
        cairo.rectangle(cr, x, y, w, h)
        cairo.fill(cr)
        local ar, ag, ab = G.hex_to_rgba(T.accent or "#8ec07c")
        cairo.set_rgb(cr, ar, ag, ab)
        cairo.rectangle(cr, x, y + h - 2, w, 2)
        cairo.fill(cr)
    elseif self.hover then
        local r, g, b = G.hex_to_rgba(T.bg_focus or "#3c3836")
        cairo.set_rgba(cr, r, g, b, 0.55)
        cairo.rectangle(cr, x, y, w, h)
        cairo.fill(cr)
    end

    local fg
    if self.is_active then
        fg = T.fg_rgb or { 0.9, 0.9, 0.9 }
    else
        fg = T.muted_rgb or { 0.5, 0.5, 0.5 }
    end
    local dn = self._display_name or self.name or ""
    local _, lh = pango.measure(dn, FONT)
    pango.draw_text(cr, x + PAD_X, y + (h - lh) / 2,
        dn, FONT,
        { r = fg[1], g = fg[2], b = fg[3] })

    if self.hover or self.is_active then
        local cx = x + w - PAD_X - CLOSE_SIZE / 2
        local cy = y + h / 2
        local r2 = CLOSE_SIZE / 2
        if self.close_hover then
            local hr, hg, hb = G.hex_to_rgba(T.urgent or "#cc241d")
            cairo.set_rgba(cr, hr, hg, hb, 0.3)
            cairo.new_sub_path(cr)
            cairo.arc(cr, cx, cy, r2, 0, 2 * math.pi)
            cairo.fill(cr)
        end
        local cc
        if self.close_hover then
            cc = T.fg_rgb or { 1, 1, 1 }
        else
            cc = T.muted_rgb or { 0.5, 0.5, 0.5 }
        end
        cairo.set_rgb(cr, cc[1], cc[2], cc[3])
        cairo.set_line_width(cr, 1.4)
        local d = r2 * 0.45
        cairo.move_to(cr, cx - d, cy - d)
        cairo.line_to(cr, cx + d, cy + d)
        cairo.stroke(cr)
        cairo.new_sub_path(cr)
        cairo.move_to(cr, cx + d, cy - d)
        cairo.line_to(cr, cx - d, cy + d)
        cairo.stroke(cr)
    end
end

function TabButton:on_mouse_press(mx, my, button)
    if button ~= 1 then return end
    if self:_close_hit(mx) then
        if self.on_close then self.on_close(self.id) end
    else
        if self.on_select then self.on_select(self.id) end
    end
end

-- La rueda sobre una tab scrollea la barra. Sin esta delegacion
-- el dispatch entrega el evento al TabButton (getByXY devuelve el
-- widget mas profundo), que no maneja on_wheel, y el evento se
-- pierde antes de llegar al TabsBar.
function TabButton:on_wheel(direction)
    if self.parent_bar then
        self.parent_bar:on_wheel(direction)
    end
end

-- ── TabsBar ─────────────────────────────────────────────────
local TabsBar = setmetatable({}, { __index = Area })
TabsBar.__index = TabsBar

function TabsBar.new(theme, callbacks, opts)
    opts = opts or {}
    local self = setmetatable(Area.new({}), TabsBar)
    self.theme     = theme
    self.callbacks = callbacks or {}
    self.tabs      = {}
    self.by_id     = {}
    self.active_id = nil

    -- Constantes parametrizables.
    self.bar_h          = opts.bar_h          or 26
    self.pad_x          = opts.pad_x          or 10
    self.gap            = opts.gap            or 2
    self.close_size     = opts.close_size     or 14
    self.plus_w         = opts.plus_w         or 30
    self.wheel_step     = opts.wheel_step     or 120
    self.font           = opts.font           or "DejaVu Sans 10"
    self.max_name_chars = opts.max_name_chars or 22

    -- auto_hide: con 0 o 1 tab la barra ocupa altura 0 y no
    -- dibuja; reaparece al crear la segunda. set_tabs ajusta
    -- min_h/max_h cuando cambia la visibilidad.
    self.auto_hide = opts.auto_hide and true or false
    if self.auto_hide then
        self.min_h, self.max_h = 0, 0
    else
        self.min_h, self.max_h = self.bar_h, self.bar_h
    end
    self.min_w, self.max_w = 60, 10000

    self._new_btn_hover = false
    self._new_btn_offset = 0
    self._pending_ensure_active = false
    self._scroll_x   = 0
    self._content_w  = 0
    self._visible_w  = 0
    self._scroll_max = 0
    return self
end

-- Sincroniza la lista de botones con la lista de tabs.
--
-- Reusa los botones existentes (indexados por id) en lugar de
-- destruirlos y recrearlos. Recrear rompia el layout: el Group
-- padre ya habia llamado layout() sobre los botones viejos, y los
-- nuevos quedaban con rect 0,0,0,0 hasta el siguiente resize.
function TabsBar:set_tabs(list, active_id)
    local cbs = self.callbacks
    local new_by_id = {}
    local new_tabs = {}

    for _, t in ipairs(list) do
        local btn = self.by_id[t.id]
        if btn then
            btn:set_name(t.name)
        else
            btn = TabButton.new(self.theme, t.id, t.name,
                cbs.on_select, cbs.on_close, self)
            btn.window = self.window
        end
        btn:set_active(t.id == active_id)
        new_tabs[#new_tabs + 1] = btn
        new_by_id[t.id] = btn
    end

    self.tabs = new_tabs
    self.by_id = new_by_id
    self.active_id = active_id

    self:_recalc_content()

    -- Marcar para ajustar el scroll una sola vez. Si corriera en
    -- cada layout, revertiria el scroll manual que hace el usuario
    -- con la rueda: on_wheel -> invalidate_layout -> layout ->
    -- _ensure_active_visible traeria el scroll de vuelta a la
    -- posicion de la activa. El flag se consume en el proximo
    -- layout y no se vuelve a marcar hasta el proximo set_tabs.
    self._pending_ensure_active = true

    if self.auto_hide then
        local new_h = (#self.tabs <= 1) and 0 or self.bar_h
        if self.min_h ~= new_h then
            self.min_h, self.max_h = new_h, new_h
        end
    end

    self:invalidate_layout()
    self:damage()
end

-- Ancho total del contenido (tabs + gaps + "+"). El "+" forma
-- parte del contenido scrolleable: va pegado a la ultima tab y se
-- desplaza con el scroll, como en un navegador.
function TabsBar:_recalc_content()
    local total = 0
    for i, btn in ipairs(self.tabs) do
        total = total + btn.min_w
        if i < #self.tabs then total = total + self.gap end
    end
    if #self.tabs > 0 then
        total = total + self.gap
    end
    self._new_btn_offset = total
    total = total + self.plus_w
    self._content_w = total
end

function TabsBar:_clamp_scroll()
    local visible = self:getWidth()
    if visible < 0 then visible = 0 end
    self._visible_w = visible
    local max = self._content_w - visible
    if max < 0 then max = 0 end
    self._scroll_max = max
    if self._scroll_x > max then self._scroll_x = max end
    if self._scroll_x < 0 then self._scroll_x = 0 end
end

-- Ajusta _scroll_x para que la tab activa quede visible. Si no
-- cabe por la izquierda, la alinea al borde izquierdo. Si no cabe
-- por la derecha, al borde derecho. Con 4px de padding.
function TabsBar:_ensure_active_visible()
    if not self.active_id then return end
    local idx
    for i, btn in ipairs(self.tabs) do
        if btn.id == self.active_id then idx = i; break end
    end
    if not idx then return end

    local x = 0
    for i = 1, idx - 1 do
        x = x + self.tabs[i].min_w + self.gap
    end
    local w = self.tabs[idx].min_w

    local sx = self._scroll_x
    local vw = self._visible_w
    if x < sx then
        self._scroll_x = x - 4
    elseif x + w > sx + vw then
        self._scroll_x = x + w - vw + 4
    end
    self:_clamp_scroll()
end

function TabsBar:_hit_new(mx)
    local bx = self._new_btn_x
    if not bx then return false end
    return mx >= bx and mx < bx + self.plus_w
end

function TabsBar:askMinMax(minw, minh, maxw, maxh)
    return minw + self.min_w, minh + self.min_h,
           maxw + 10000, maxh + self.max_h
end

function TabsBar:set_window(win)
    self.window = win
    for _, btn in ipairs(self.tabs) do
        btn.window = win
    end
end

function TabsBar:layout(x0, y0, x1, y1)
    Area.layout(self, x0, y0, x1, y1)

    self:_recalc_content()
    self:_clamp_scroll()
    if self._pending_ensure_active then
        self:_ensure_active_visible()
        self._pending_ensure_active = false
    end

    local x = x0 - self._scroll_x
    for _, btn in ipairs(self.tabs) do
        btn:layout(x, y0, x + btn.min_w, y0 + self.bar_h)
        x = x + btn.min_w + self.gap
    end

    -- El "+" sigue a la ultima tab. _new_btn_offset es relativo al
    -- x0 del widget; al restar el scroll queda el offset de dibujo.
    self._new_btn_x = self._new_btn_offset - self._scroll_x
end

function TabsBar:draw(cr)
    if self.auto_hide and #self.tabs <= 1 then return end
    local T = self.theme
    local bg = T.bg_rgb or { 0.1, 0.1, 0.1 }
    cairo.set_rgb(cr, bg[1], bg[2], bg[3])
    cairo.rectangle(cr, self.x0, self.y0,
        self:getWidth(), self:getHeight())
    cairo.fill(cr)

    -- Las tabs se dibujan con clip a todo el ancho. El "+" va
    -- encima con fondo solido (mas abajo), tapando cualquier tab
    -- que quede parcialmente debajo, como en un navegador.
    cairo.save(cr)
    cairo.rectangle(cr, self.x0, self.y0,
        self:getWidth(), self:getHeight())
    cairo.clip(cr)
    for _, btn in ipairs(self.tabs) do
        btn:draw(cr)
    end
    cairo.restore(cr)

    local bx = self.x0 + self._new_btn_x
    local by = self.y0

    cairo.set_rgb(cr, bg[1], bg[2], bg[3])
    cairo.rectangle(cr, bx, by, self.plus_w, self.bar_h)
    cairo.fill(cr)

    if self._new_btn_hover then
        local r, g, b = G.hex_to_rgba(T.bg_focus or "#3c3836")
        cairo.set_rgba(cr, r, g, b, 0.55)
        cairo.rectangle(cr, bx, by, self.plus_w, self.bar_h)
        cairo.fill(cr)
    end
    local cc = T.fg_rgb or { 0.9, 0.9, 0.9 }
    cairo.set_rgb(cr, cc[1], cc[2], cc[3])
    cairo.set_line_width(cr, 1.6)
    local cx = bx + self.plus_w / 2
    local cy = by + self.bar_h / 2
    local d = 5
    cairo.move_to(cr, cx - d, cy)
    cairo.line_to(cr, cx + d, cy)
    cairo.move_to(cr, cx, cy - d)
    cairo.line_to(cr, cx, cy + d)
    cairo.stroke(cr)
end

-- Devuelve el widget bajo (x, y) o self.
function TabsBar:getByXY(x, y)
    if x < self.x0 or x >= self.x1 or y < self.y0 or y >= self.y1 then
        return nil
    end
    -- El "+" no es un widget hijo. Lo tratamos como parte del
    -- TabsBar mismo (el hit test lo maneja on_mouse_press).
    if self:_hit_new(x - self.x0) then
        return self
    end
    for _, btn in ipairs(self.tabs) do
        local hit = btn:getByXY(x, y)
        if hit then return hit end
    end
    return self
end

function TabsBar:on_mouse_move(mx, my)
    local nh = self:_hit_new(mx)
    if nh ~= self._new_btn_hover then
        self._new_btn_hover = nh
        self:damage()
    end
end

function TabsBar:set_hover(v)
    Area.set_hover(self, v)
    if not v and self._new_btn_hover then
        self._new_btn_hover = false
        self:damage()
    end
end

function TabsBar:on_mouse_press(mx, my, button)
    if button ~= 1 then return end
    if self:_hit_new(mx) then
        if self.callbacks.on_new then self.callbacks.on_new() end
    end
end

-- Rueda del mouse: scroll horizontal. direction 4 = arriba,
-- 5 = abajo (convencion X). Mapeamos ambos a scroll horizontal.
function TabsBar:on_wheel(direction)
    if self._scroll_max <= 0 then return end
    local delta = (direction == 4) and -self.wheel_step or self.wheel_step
    self._scroll_x = self._scroll_x + delta
    self:_clamp_scroll()
    self:invalidate_layout()
    self:damage()
end

M.new = function(theme, callbacks, opts)
    return TabsBar.new(theme, callbacks, opts)
end

return M
