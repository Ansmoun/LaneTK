-- tests/tooltip_spec.lua — suite de la unidad Tooltip (BRAVO, LaneTK).
-- Lógica pura del widget con stubs de FFI/XCB/cairo/pango/anim:
-- corre con luajit (produción) o cualquier Lua 5.1+ sin X11.
-- Uso: LUA_PATH="./src/?.lua;./src/?/init.lua" luajit tests/tooltip_spec.lua
--
-- Sin X11 ni forks. Cada test imprime "ok <nombre>"; aborta con
-- error y mensaje al primer fallo.

local tests_done = 0
local function ok(name)
    tests_done = tests_done + 1
    print(string.format("ok %s", name))
end
local function eq(a, b, msg)
    if a ~= b then
        error(string.format("FALLO: %s (esperado %s, obtenido %s)",
            msg or "?", tostring(b), tostring(a)), 2)
    end
end

-- ── stubs ───────────────────────────────────────────────────────

local made_windows = {}
local shape_calls = {}
package.preload["lib.window"] = function()
    local W = {}
    function W.new(srv, opts)
        local w = {
            opts = opts, id = 7, destroyed = false,
            width = opts.width, height = opts.height,
            damage_all_calls = 0, draw_calls = 0, close_reason = nil,
        }
        function w:damage_all() self.damage_all_calls = self.damage_all_calls + 1 end
        function w:draw() self.draw_calls = self.draw_calls + 1 end
        function w:close(reason)
            self.destroyed = true
            self.close_reason = reason
        end
        made_windows[#made_windows + 1] = w
        return w
    end
    return W
end

package.preload["lib.xcb"] = function()
    local X = {
        SHAPE_KIND = { Bounding = 0, Input = 1 },
        pointer = { x = 100, y = 100 },
    }
    function X.query_pointer(conn)
        return X.pointer.x, X.pointer.y
    end
    function X.shape_rectangles(conn, wid, rects, opts)
        shape_calls[#shape_calls + 1] = { kind = opts.kind, n = #rects }
        return true
    end
    function X.flush(conn) end
    return X
end

local rgba_calls = {}
package.preload["lib.cairo"] = function()
    local C = {}
    function C.set_rgb(cr, r, g, b) end
    function C.set_rgba(cr, r, g, b, a)
        rgba_calls[#rgba_calls + 1] = { r = r, g = g, b = b, a = a }
    end
    function C.rounded_rect(cr, x, y, w, h, r)
        eq(w > 0, true, "rounded_rect con ancho positivo")
    end
    function C.fill(cr) end
    function C.stroke(cr) end
    function C.set_line_width(cr, w) end
    function C.paint(cr) end
    return C
end

package.preload["lib.pango"] = function()
    local P = {}
    -- 7 px por caracter: determinista y suficiente para assert ancho.
    function P.measure(text, font) return #(text or "") * 7 end
    function P.draw_text(cr, x, y, text, font, opts)
        rgba_calls[#rgba_calls + 1] = { text = text, a = opts.a }
    end
    return P
end

local anim_handles = {}
package.preload["lib.anim"] = function()
    local A = {
        EASE = { out_quad = function(t) return t end,
                 linear = function(t) return t end },
    }
    function A.is_ready() return true end
    function A.tween_custom(area, apply_fn, dur, ease, on_done)
        local h = { kind = "tween", dur = dur, cancelled = false }
        function h.cancel() h.cancelled = true end
        apply_fn(0.5)
        apply_fn(1)
        anim_handles[#anim_handles + 1] = h
        return h
    end
    function A.delay(ms, fn)
        -- Imita la semantica real de anim: un handle cancelado no
        -- dispara on_done (tick lo salta por a.done).
        local h = { kind = "delay", ms = ms, cancelled = false }
        function h.cancel() h.cancelled = true end
        function h.fire() if not h.cancelled then fn() end end
        anim_handles[#anim_handles + 1] = h
        return h
    end
    return A
end

local warnings = {}
package.preload["lib.log"] = function()
    return {
        warn = function(tag, fmt, ...) warnings[#warnings + 1] = tostring(fmt) end,
        info = function() end,
        error = function() end,
    }
end

package.preload["lib.screens"] = function()
    return { list = function()
        return { { x = 0, y = 0, w = 1280, h = 800 } }
    end }
end

local srv = { conn = {}, windows = {} }
local THEME = {
    bg_card_rgb = { 0.1, 0.1, 0.1 },
    bg_rgb = { 0.12, 0.12, 0.12 },
    separator_rgb = { 0.3, 0.3, 0.3 },
    fg_rgb = { 0.9, 0.9, 0.9 },
    accent_rgb = { 0.5, 0.6, 0.9 },
}

local Tooltip = require("lib.widgets.tooltip")

-- ── tests ───────────────────────────────────────────────────────

do -- 1. show crea ventana menu, override_redirect, sin grab
    made_windows, shape_calls, rgba_calls, anim_handles = {}, {}, {}, {}
    local tip = Tooltip.show(srv, THEME, { text = "hola" })
    local w = made_windows[#made_windows]
    eq(w.opts.kind, "menu", "kind menu")
    eq(w.opts.override_redirect, true, "override_redirect")
    eq(#shape_calls, 2, "dos mascaras shape")
    eq(shape_calls[1].kind, 0, "bounding primero")
    eq(shape_calls[2].kind, 1, "input segundo")
    eq(shape_calls[2].n, 0, "input vacio (pass-through)")
    ok("show: ventana y mascaras")
end

do -- 2. fade-in y auto-cierre con timeout
    made_windows, shape_calls, rgba_calls, anim_handles = {}, {}, {}, {}
    local tip = Tooltip.show(srv, THEME, { text = "abc", timeout_ms = 3000 })
    local w = made_windows[#made_windows]
    eq(tip.reveal, 1, "fade termina en 1")
    eq(anim_handles[1].kind, "tween", "hay tween de entrada")
    eq(anim_handles[2].kind, "delay", "hay delay de timeout")
    eq(anim_handles[2].ms, 3000, "timeout respetado")
    -- El on_draw debe pintar bg y texto con alpha = reveal.
    local fake_cr = {}
    w.opts.on_draw(fake_cr, w.width, w.height)
    local saw_text = false
    for _, c in ipairs(rgba_calls) do
        if c.text == "abc" and c.a == 1 then saw_text = true end
    end
    eq(saw_text, true, "texto pintado con alpha final")
    -- Auto-cierre por el handle de timeout.
    anim_handles[2].fire()
    eq(w.destroyed, true, "timeout cierra la ventana")
    eq(w.close_reason, "tooltip", "razon de cierre tooltip")
    tip.close()  -- doble close: no debe fallar
    eq(tip.close ~= nil, true, "close idempotente no explota")
    ok("show: fade + timeout + close idempotente")
end

do -- 3. geometria: padding y multi-linea
    made_windows, shape_calls, rgba_calls, anim_handles = {}, {}, {}, {}
    Tooltip.show(srv, THEME, { text = "a\nbb" })
    local w = made_windows[#made_windows]
    -- pango stub: 7 px/char; pad_x 8*2; line_h 16; pad_y 4*2.
    eq(w.width, 2 * 7 + 16, "ancho = linea mas larga + padding")
    eq(w.height, 2 * 16 + 8, "alto = 2 lineas + padding")
    ok("show: geometria multi-linea")
end

do -- 4. anchor a widget: posicion bajo el widget, clamp al monitor
    made_windows, shape_calls, rgba_calls, anim_handles = {}, {}, {}, {}
    local win = { x = 400, y = 300 }
    local widget = { window = win, x0 = 10, y0 = 20,
                     getWidth = function() return 80 end,
                     getHeight = function() return 24 end }
    Tooltip.show(srv, THEME, { text = "x", anchor = {
        window = win, x0 = 10, y0 = 20, widget = widget } })
    local w = made_windows[#made_windows]
    eq(w.opts.x, 400 + 10 + math.floor((80 - w.width) / 2),
       "x centrado en el widget")
    eq(w.opts.y, 300 + 20 + 24 + 2, "y debajo del widget con gap 2")
    ok("show: anchor a widget")
end

do -- 5. sin anchor: junto al cursor del stub
    made_windows, shape_calls, rgba_calls, anim_handles = {}, {}, {}, {}
    Tooltip.show(srv, THEME, { text = "x" })
    local w = made_windows[#made_windows]
    eq(w.opts.x, 100, "x del cursor")
    eq(w.opts.y, 100, "y del cursor")
    ok("show: fallback al cursor")
end

do -- 6. attach: encadena on_hover previo, spawn con delay, cierre en leave
    made_windows, shape_calls, rgba_calls, anim_handles = {}, {}, {}, {}
    local prev_called = 0
    local widget = {
        window = { x = 0, y = 0 },
        x0 = 0, y0 = 0,
        getWidth = function() return 50 end,
        getHeight = function() return 20 end,
        opts = { on_hover = function() prev_called = prev_called + 1 end },
    }
    local handle = Tooltip.attach(srv, widget, THEME, {
        text = "tip", delay_ms = 400, timeout_ms = 9000 })
    -- hover entra: programa delay, no muestra todavia
    widget.opts.on_hover(widget, true)
    eq(prev_called, 1, "on_hover previo encadenado")
    eq(anim_handles[1].kind, "delay", "spawn programado")
    eq(anim_handles[1].ms, 400, "delay de attach respetado")
    eq(#made_windows, 0, "aun sin ventana durante el delay")
    -- delay vence: aparece la ventana, anclada bajo el widget
    -- (widget window en 0,0; x0=0, y0=0; 50x20; gap 2).
    anim_handles[1].fire()
    eq(#made_windows, 1, "tooltip tras el delay")
    local w = made_windows[1]
    -- pango stub: "tip" = 21 px de texto + 16 de padding = 37.
    eq(w.opts.x, math.floor((50 - 37) / 2), "x centrado en el widget")
    eq(w.opts.y, 22, "y debajo del widget (y0+alto+gap)")
    -- hover sale: cancela pendiente y cierra
    local closed_before = w.destroyed
    widget.opts.on_hover(widget, false)
    eq(w.destroyed, not closed_before, "leave cierra la ventana")
    ok("attach: encadena, delay, leave cierra")
end

do -- 7. attach sin window en el widget: anchor nil, cursor fallback
    made_windows, shape_calls, rgba_calls, anim_handles = {}, {}, {}, {}
    local widget = { x0 = 0, y0 = 0, opts = {} }
    Tooltip.attach(srv, widget, THEME, { text = "tip", delay_ms = 0 })
    widget.opts.on_hover(widget, true)
    anim_handles[#anim_handles].fire()
    local w = made_windows[#made_windows]
    eq(w.opts.anchor, nil, "sin window ref, sin anchor")
    eq(w.opts.x, 100, "cayo junto al cursor")
    ok("attach: fallback a cursor sin window ref")
end

do -- 8. leave antes del delay: cancela el spawn, cero ventanas
    made_windows, shape_calls, rgba_calls, anim_handles = {}, {}, {}, {}
    local widget = { x0 = 0, y0 = 0,
                     window = { x = 0, y = 0 },
                     getWidth = function() return 10 end,
                     getHeight = function() return 10 end, opts = {} }
    Tooltip.attach(srv, widget, THEME, { text = "tip", delay_ms = 400 })
    widget.opts.on_hover(widget, true)
    widget.opts.on_hover(widget, false)
    eq(anim_handles[1].cancelled, true, "delay cancelado en leave")
    anim_handles[1].fire()  -- un delay cancelado no debe crear ventana
    eq(#made_windows, 0, "spawn cancelado no crea ventana")
    ok("attach: leave cancela el spawn")
end

print(string.format("\n%d/%d tests ok — tooltip_spec VERDE", tests_done, tests_done))
