-- Tooltip: burbuja flotante de texto, anclada a un widget o al cursor.
-- Pasa el raton de largo (mascara Input vacia) y cierra sola al salir
-- el hover o al agotar su timeout.
--
-- Uso:
--   local Tooltip = require("lib.widgets.tooltip")
--   -- automatico con hover del widget:
--   Tooltip.attach(srv, widget, theme, { text = "Guardar (Ctrl+S)" })
--   -- manual, cerca del cursor:
--   local tip = Tooltip.show(srv, theme, { text = "..." })
--   tip:close()
--
-- Sin sombra real (ARGB) todavia: borde redondeado como popover.lua.
-- Sombra con composicion queda como PENDIENTE.

local Window = require("lib.window")
local xcb    = require("lib.xcb")
local cairo  = require("lib.cairo")
local pango  = require("lib.pango")
local anim   = require("lib.anim")
local log    = require("lib.log")

local M = {}

-- Aproxima un rect redondeado w*h (radio r) con runs verticales.
-- Misma tecnica que popover.lua (su version es local; duplicar aqui
-- evita exponerla y acoplar tooltip al popover).
local function rounded_rects(w, h, r)
    r = math.min(r or 0, math.floor(h / 2), math.floor(w / 2))
    if r <= 0 then return { { 0, 0, w, h } } end
    local r2 = r * r
    local rects = {}
    local function dx_at(y)
        local dx = 0
        if y < r then
            local dy = r - y - 0.5
            local sq = r2 - dy * dy
            if sq > 0 then dx = r - math.floor(math.sqrt(sq) + 0.5) end
        elseif y >= h - r then
            local dy = y - (h - r) + 0.5
            local sq = r2 - dy * dy
            if sq > 0 then dx = r - math.floor(math.sqrt(sq) + 0.5) end
        end
        if dx < 0 then dx = 0 end
        return dx
    end
    local prev_dx, run_y0 = nil, nil
    local function flush(y_end)
        if prev_dx ~= nil then
            local rw = w - 2 * prev_dx
            if rw > 0 then
                rects[#rects + 1] = { prev_dx, run_y0, rw, y_end - run_y0 }
            end
        end
    end
    local y = 0
    while y < h and y < r do
        local dx = dx_at(y)
        if dx ~= prev_dx then
            if prev_dx ~= nil then flush(y) end
            prev_dx, run_y0 = dx, y
        end
        y = y + 1
    end
    local flat_end = h - r - 1
    if y <= flat_end then
        if prev_dx ~= 0 then
            if prev_dx ~= nil then flush(y) end
            prev_dx, run_y0 = 0, y
        end
        y = flat_end + 1
    end
    while y < h do
        local dx = dx_at(y)
        if dx ~= prev_dx then
            if prev_dx ~= nil then flush(y) end
            prev_dx, run_y0 = dx, y
        end
        y = y + 1
    end
    if prev_dx ~= nil then flush(h) end
    return rects
end

local function apply_mask(srv, win, radius, pass_input)
    if not win or win.destroyed or not srv then return end
    local ok, err = pcall(function()
        local rects = rounded_rects(win.width, win.height, radius)
        xcb.shape_rectangles(srv.conn, win.id, rects,
            { kind = xcb.SHAPE_KIND.Bounding })
        -- El tooltip no es interactivo: con Input vacio los clicks
        -- atraviesan la burbuja y caen en lo que haya debajo.
        if pass_input then
            xcb.shape_rectangles(srv.conn, win.id, {},
                { kind = xcb.SHAPE_KIND.Input })
        end
        xcb.flush(srv.conn)
    end)
    if not ok then log.warn("tooltip", "mask: %s", tostring(err)) end
end

-- Clamp de un rect x,y,w,h al bounding box de todos los monitores.
local function clamp_to_screens(x, y, w, h)
    local ok, screens = pcall(require, "lib.screens")
    if not ok or not screens or not screens.list then return x, y end
    local minx, miny = math.huge, math.huge
    local maxx, maxy = -math.huge, -math.huge
    for _, m in ipairs(screens.list() or {}) do
        local mx, my = m.x or 0, m.y or 0
        local mw = m.w or m.width or m.width_in_pixels or 0
        local mh = m.h or m.height or m.height_in_pixels or 0
        if mw > 0 and mh > 0 then
            if mx    < minx then minx = mx    end
            if my    < miny then miny = my    end
            if mx+mw > maxx then maxx = mx+mw end
            if my+mh > maxy then maxy = my+mh end
        end
    end
    if minx == math.huge then return x, y end
    if x     < minx then x = minx     end
    if y     < miny then y = miny     end
    if x + w > maxx then x = maxx - w end
    if y + h > maxy then y = maxy - h end
    return x, y
end

-- Mide el texto y devuelve (w, h) del tooltip completo.
-- Cada linea de opts.text (si hay \n) es una fila; el ancho es el
-- de la linea mas larga. Sin wrap: el tooltip es corto por diseño,
-- y wrap por pango-medida por linea es trabajo de U2 si hace falta.
local function measure(text, font, pad_x, pad_y, line_h)
    local max_w = 0
    local lines = 0
    for line in ((text or "") .. "\n"):gmatch("([^\n]*)\n") do
        lines = lines + 1
        local tw = pango.measure(line, font)
        if tw > max_w then max_w = tw end
    end
    if lines == 0 then lines = 1 end
    return max_w + pad_x * 2, lines * line_h + pad_y * 2
end

-- ── show ────────────────────────────────────────────────────────
-- One-shot. Crea la ventana, anima la entrada y devuelve handle
-- con :close(). Opciones:
--   text      (req)  texto a mostrar (\n = linea nueva)
--   theme     (req)  paleta activa (bg/fg/separator/accent)
--   font             "DejaVu Sans 10" por defecto
--   x, y             posicion absoluta; si faltan, junto al cursor
--   anchor           { window = win, x0 = , y0 = , widget = area }
--                    posiciona bajo el widget (o encima si no cabe)
--   delay_ms         ms de fade-in (default 120)
--   timeout_ms       ms hasta auto-cierre; nil = queda hasta close()
function M.show(srv, theme, opts)
    opts = opts or {}
    local font   = opts.font or "DejaVu Sans 10"
    local pad_x  = 8
    local pad_y  = 4
    local line_h = 16
    local text   = opts.text or ""
    local w, h   = measure(text, font, pad_x, pad_y, line_h)

    -- Posicion: anchor de widget > x/y > cursor.
    local x, y
    local anchor = opts.anchor
    if anchor and anchor.window then
        local awin = anchor.window
        local ax = awin.x + (anchor.x0 or 0)
        local ay = awin.y + (anchor.y0 or 0)
        local aw, ah
        if anchor.widget and anchor.widget.getWidth then
            aw = anchor.widget:getWidth()
            ah = anchor.widget:getHeight()
        end
        aw = aw or 0
        ah = ah or 0
        local gap = 2
        x = ax + math.floor((aw - w) / 2)
        y = ay + ah + gap
        x, y = clamp_to_screens(x, y, w, h)
        -- Si taparia al widget (no cupo debajo tras el clamp),
        -- reintentar encima del widget.
        if y < ay + ah and y + h > ay then
            local ax2, ay2 = clamp_to_screens(
                ax + math.floor((aw - w) / 2), ay - h - gap, w, h)
            if ay2 + h <= ay then y = ay2 end
            x = ax2
        end
    elseif opts.x ~= nil and opts.y ~= nil then
        x, y = opts.x, opts.y
    else
        local ok, cx, cy = pcall(xcb.query_pointer, srv.conn)
        if ok then x, y = cx, cy end
    end
    x = x or 0
    y = y or 0
    x, y = clamp_to_screens(x, y, w, h)

    local self = {
        reveal = 0,
        _handles = {},
    }
    local win
    local closed = false

    function self.damage()
        if win and not win.destroyed then win:damage_all() end
    end

    local function cancel_handles()
        for _, hd in ipairs(self._handles) do
            pcall(hd.cancel)
        end
        self._handles = {}
    end

    function self.close()
        if closed then return end
        closed = true
        cancel_handles()
        if win and not win.destroyed then
            win:close("tooltip")
        end
        win = nil
        if opts.on_close then
            local ok, err = pcall(opts.on_close)
            if not ok then
                log.warn("tooltip", "on_close: %s", tostring(err))
            end
        end
    end

    win = Window.new(srv, {
        kind = "menu",
        override_redirect = true,
        x = x, y = y, width = w, height = h,
        title = "tooltip",
        on_draw = function(cr, cw, ch)
            local bg  = theme.bg_card_rgb or theme.bg_rgb or { 0.1, 0.1, 0.1 }
            local sep = theme.separator_rgb or { 0.3, 0.3, 0.3 }
            local fg  = theme.fg_rgb or { 0.9, 0.9, 0.9 }
            local rev = self.reveal
            cairo.set_rgba(cr, bg[1], bg[2], bg[3], rev)
            cairo.rounded_rect(cr, 0, 0, cw, ch, 6)
            cairo.fill(cr)
            cairo.set_rgba(cr, sep[1], sep[2], sep[3], rev)
            cairo.set_line_width(cr, 1)
            cairo.rounded_rect(cr, 0.5, 0.5, cw - 1, ch - 1, 5.5)
            cairo.stroke(cr)
            local ly = pad_y
            for line in (text .. "\n"):gmatch("([^\n]*)\n") do
                pango.draw_text(cr, pad_x, ly, line, font,
                    { r = fg[1], g = fg[2], b = fg[3], a = rev })
                ly = ly + line_h
            end
        end,
    })
    apply_mask(srv, win, 6, true)

    -- Fade-in de entrada. Sin anim.init previo (uso de server crudo),
    -- se muestra directo: un tooltip no justifica exigir anim.
    if anim.is_ready() then
        local dur = opts.delay_ms or 120
        self._handles[#self._handles + 1] = anim.tween_custom(
            self, function(e) self.reveal = e end, dur, anim.EASE.out_quad)
        if opts.timeout_ms then
            self._handles[#self._handles + 1] = anim.delay(
                opts.timeout_ms, function() self.close() end)
        end
    else
        self.reveal = 1
        win:damage_all()
        win:draw()
    end

    return self
end

-- ── attach ──────────────────────────────────────────────────────
-- Conecta el tooltip al hover de un widget. Encadena cualquier
-- on_hover que el widget ya tuviera (no lo pisa). Cierra el tooltip
-- activo y cancela el delay pendiente al salir el hover.
--
-- Opciones de Tooltip.attach (ademas de las de show):
--   delay_ms  ms entre hover y aparicion (default 400)
--   timeout   alias de timeout_ms
function M.attach(srv, widget, theme, opts)
    opts = opts or {}
    local active = nil
    local pending = nil

    local function close_active()
        if active then
            active:close()
            active = nil
        end
        if pending then
            pcall(pending.cancel)
            pending = nil
        end
    end

    local prev = widget.opts and widget.opts.on_hover or nil
    widget.opts.on_hover = function(w, v)
        if prev then
            local ok, err = pcall(prev, w, v)
            if not ok then
                log.warn("tooltip", "on_hover previo: %s", tostring(err))
            end
        end
        if v then
            local function spawn()
                pending = nil
                if active then return end
                local aopts = {}
                for k, val in pairs(opts) do aopts[k] = val end
                -- No todos los widgets guardan su Window (set_window
                -- es opt-in del widget). Sin referencia, el tooltip
                -- sale junto al cursor, que sigue siendo correcto.
                local awin = w.window or w.win
                if awin then
                    aopts.anchor = {
                        window = awin,
                        x0 = w.x0 or 0, y0 = w.y0 or 0,
                        widget = w,
                    }
                end
                active = M.show(srv, theme, aopts)
            end
            local d = opts.delay_ms or 400
            if anim.is_ready() then
                pending = anim.delay(d, spawn)
            else
                spawn()
            end
        else
            close_active()
        end
    end

    return {
        close = close_active,
    }
end

return M
