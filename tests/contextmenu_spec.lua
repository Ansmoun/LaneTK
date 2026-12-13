-- tests/contextmenu_spec.lua — suite de la unidad ContextMenu (BRAVO, LaneTK).
-- Lógica pura del widget con stubs de FFI/XCB/cairo/pango/anim:
-- corre con luajit o cualquier Lua 5.1+ sin X11.
-- Uso: LUA_PATH="./src/?.lua;./src/?/init.lua" luajit tests/contextmenu_spec.lua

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
local grab_count, ungrab_count, focus_count = 0, 0, 0
package.preload["lib.window"] = function()
    local W = {}
    function W.new(srv, opts)
        local w = {
            opts = opts, id = 7, conn = 42, destroyed = false,
            x = opts.x, y = opts.y,
            width = opts.width, height = opts.height,
            damage_all_calls = 0,
        }
        function w:damage_all() self.damage_all_calls = self.damage_all_calls + 1 end
        function w:set_input_focus() focus_count = focus_count + 1 end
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
    local X = {}
    function X.grab_pointer(conn, wid) grab_count = grab_count + 1 end
    function X.ungrab_pointer(conn) ungrab_count = ungrab_count + 1 end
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
    function C.rectangle(cr, x, y, w, h) end
    function C.fill(cr) end
    function C.stroke(cr) end
    function C.set_line_width(cr, w) end
    function C.paint(cr) end
    return C
end

package.preload["lib.pango"] = function()
    local P = {}
    function P.measure(text, font) return #(text or "") * 7, 14 end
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
        apply_fn(0.5); if area.damage then area:damage() end
        apply_fn(1);   if area.damage then area:damage() end
        anim_handles[#anim_handles + 1] = h
        return h
    end
    function A.delay(ms, fn)
        local h = { kind = "delay", ms = ms, cancelled = false }
        function h.cancel() h.cancelled = true end
        function h.fire() if not h.cancelled then fn() end end
        anim_handles[#anim_handles + 1] = h
        return h
    end
    return A
end

local timeouts = {}
local function make_srv()
    timeouts = {}
    return {
        block_input = function() end,
        add_timeout = function(s, ms, fn)
            local h = { ms = ms, cancelled = false }
            function h.cancel() h.cancelled = true end
            timeouts[#timeouts + 1] = { h = h, fn = fn }
            return h
        end,
    }
end

package.loaded["lib.widgets.contextmenu"] = nil
local CM = require("lib.widgets.contextmenu")

local ITEM_H, PAD_Y = 26, 6

local function reset()
    made_windows, rgba_calls, anim_handles = {}, {}, {}
    grab_count, ungrab_count, focus_count = 0, 0, 0
end

-- ── tests ───────────────────────────────────────────────────────

do -- 1. show: ventana, tamaño, grab y focus
    reset()
    local srv = make_srv()
    local parent = { width = 800, height = 600 }
    local cm = CM.new(srv, parent, { bg_card_rgb = {0.1,0.1,0.1},
        fg_rgb = {1,1,1}, muted_rgb = {0.5,0.5,0.5},
        accent_rgb = {1,0.6,0}, separator_rgb = {0.3,0.3,0.3} })
    cm:show(100, 100, {
        { label = "Abrir" },
        { label = "Cerrar" },
    })
    local w = made_windows[#made_windows]
    eq(w.width, 180, "ancho = max(min_w, texto + padding)")
    eq(w.height, PAD_Y * 2 + 2 * ITEM_H, "alto = 2 items + padding")
    eq(grab_count, 1, "grab_pointer una vez")
    eq(focus_count, 1, "input focus al abrir")
    eq(cm:is_open(), true)
    ok("show: ventana, tamaño, grab y focus")
end

do -- 2. fade-in: tween 90ms, damage y alpha final
    reset()
    local srv = make_srv()
    local parent = { width = 800, height = 600 }
    local cm = CM.new(srv, parent, { bg_card_rgb = {0.1,0.1,0.1},
        fg_rgb = {1,1,1}, muted_rgb = {0.5,0.5,0.5},
        accent_rgb = {1,0.6,0}, separator_rgb = {0.3,0.3,0.3} })
    cm:show(0, 0, { { label = "x" } })
    local w = made_windows[#made_windows]
    eq(cm.reveal, 1, "fade termina en 1")
    eq(anim_handles[#anim_handles].kind, "tween")
    eq(anim_handles[#anim_handles].dur, 90, "duración del fade")
    eq(w.damage_all_calls, 2, "damage por frame del tween")
    rgba_calls = {}
    w.opts.on_draw({}, w.width, w.height)
    eq(rgba_calls[1].a, 1, "bg pintado con alpha final")
    ok("show: fade-in con tween 90ms, damage y alpha final")
end

do -- 3. no_anim: sin tween, reveal 1, render idéntico
    reset()
    local srv = make_srv()
    local parent = { width = 800, height = 600 }
    local cm = CM.new(srv, parent, { bg_card_rgb = {0.1,0.1,0.1},
        fg_rgb = {1,1,1}, muted_rgb = {0.5,0.5,0.5},
        accent_rgb = {1,0.6,0}, separator_rgb = {0.3,0.3,0.3} })
    cm:show(0, 0, { { label = "x" } }, { no_anim = true })
    eq(#anim_handles, 0, "sin tween con no_anim")
    eq(cm.reveal, 1)
    local w = made_windows[#made_windows]
    rgba_calls = {}
    w.opts.on_draw({}, w.width, w.height)
    eq(rgba_calls[1].a, 1, "alpha opaca sin anim")
    ok("show: no_anim sin tween y alpha opaca")
end

do -- 4. click selecciona, ejecuta y cierra
    reset()
    local srv = make_srv()
    local parent = { width = 800, height = 600 }
    local clicked, closed_cb = false, false
    local cm = CM.new(srv, parent, { bg_card_rgb = {0.1,0.1,0.1},
        fg_rgb = {1,1,1}, muted_rgb = {0.5,0.5,0.5},
        accent_rgb = {1,0.6,0}, separator_rgb = {0.3,0.3,0.3} })
    cm:show(0, 0, {
        { label = "Abrir" },
        { label = "Borrar", on_click = function() clicked = true end },
    }, { on_close = function() closed_cb = true end })
    local w = made_windows[#made_windows]
    local my = PAD_Y + ITEM_H + 13
    cm:_on_press(30, my, 1)
    cm:_on_release(30, my, 1)
    eq(clicked, true, "on_click del item")
    eq(w.destroyed, true, "menú cerrado tras selección")
    eq(ungrab_count, 1, "ungrab al cerrar")
    eq(closed_cb, true, "callback on_close")
    ok("click: selecciona, ejecuta y cierra")
end

do -- 5. Escape cierra
    reset()
    local srv = make_srv()
    local parent = { width = 800, height = 600 }
    local cm = CM.new(srv, parent, { bg_card_rgb = {0.1,0.1,0.1},
        fg_rgb = {1,1,1}, muted_rgb = {0.5,0.5,0.5},
        accent_rgb = {1,0.6,0}, separator_rgb = {0.3,0.3,0.3} })
    cm:show(0, 0, { { label = "x" } })
    local w = made_windows[#made_windows]
    cm:_on_key({ pressed = true, name = "Escape" })
    eq(w.destroyed, true, "Escape cierra")
    eq(cm:is_open(), false)
    ok("teclado: Escape cierra")
end

do -- 6. header y sep: geometría y no selección
    reset()
    local srv = make_srv()
    local parent = { width = 800, height = 600 }
    local cm = CM.new(srv, parent, { bg_card_rgb = {0.1,0.1,0.1},
        fg_rgb = {1,1,1}, muted_rgb = {0.5,0.5,0.5},
        accent_rgb = {1,0.6,0}, separator_rgb = {0.3,0.3,0.3} })
    cm:show(0, 0, {
        { label = "Sección", header = true },
        { sep = true },
        { label = "Acción" },
    })
    local w = made_windows[#made_windows]
    eq(w.height, PAD_Y * 2 + ITEM_H + 1 + ITEM_H,
        "header cuenta item_h y sep cuenta 1px")
    local header_y = PAD_Y + 13
    cm:_on_press(30, header_y, 1)
    cm:_on_release(30, header_y, 1)
    eq(w.destroyed, false, "header sin on_click no cierra")
    ok("header/sep: geometría y no selección")
end

do -- 7. item con submenu: release no ejecuta ni cierra
    reset()
    local srv = make_srv()
    local parent = { width = 800, height = 600 }
    local cm = CM.new(srv, parent, { bg_card_rgb = {0.1,0.1,0.1},
        fg_rgb = {1,1,1}, muted_rgb = {0.5,0.5,0.5},
        accent_rgb = {1,0.6,0}, separator_rgb = {0.3,0.3,0.3} })
    cm:show(0, 0, {
        { label = "Abrir con", submenu = { { label = "Geany" } } },
    })
    local w = made_windows[#made_windows]
    local my = PAD_Y + 13
    cm:_on_press(30, my, 1)
    cm:_on_release(30, my, 1)
    eq(w.destroyed, false, "submenu no cierra el padre")
    ok("submenu: release en item con submenu no cierra")
end

do -- 8. close: cancela el tween y es idempotente vía is_open
    reset()
    local srv = make_srv()
    local parent = { width = 800, height = 600 }
    local cm = CM.new(srv, parent, { bg_card_rgb = {0.1,0.1,0.1},
        fg_rgb = {1,1,1}, muted_rgb = {0.5,0.5,0.5},
        accent_rgb = {1,0.6,0}, separator_rgb = {0.3,0.3,0.3} })
    cm:show(0, 0, { { label = "x" } })
    local h = anim_handles[#anim_handles]
    cm:close("test")
    eq(h.cancelled, true, "tween cancelado al cerrar")
    eq(cm.win, nil)
    cm:close("test")  -- segunda llamada: no explota
    eq(cm:is_open(), false)
    ok("close: cancela tween e idempotente")
end

print(string.format("%d/%d tests ok — contextmenu_spec VERDE", tests_done, tests_done))
