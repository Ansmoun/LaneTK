-- Test de regresión: política de foco (docs/foco-politica.md).
-- Verifica, con un server real sobre Xvfb y SIN XTEST:
--   1. WM_PROTOCOLS de una top-level contiene WM_TAKE_FOCUS; un dock no.
--   2. Sin WM, set_input_focus() cae al fallback directo (get_input_focus).
--   3. set_input_focus() en un dock es no-op.
--   4. Un WM_TAKE_FOCUS sintetizado enfoca la ventana (igual que el WM).
--   5. on_focus_in/on_focus_out disparan (FocusChange en la máscara).
-- Uso (X11 headless, ver AGENTS.md):
--   LANETK_LOG=error timeout 60 ./run tools/test-foco.lua
-- Exit 0 = PASS, 1 = FAIL.

local Server = require("lib.server")
local Window = require("lib.window")
local xcb    = require("lib.xcb")

local failed = 0
local function check(name, ok)
    if not ok then failed = failed + 1 end
    io.stderr:write(string.format("TEST %s ok=%s\n", name, tostring(ok)))
end

local srv = Server.new()
local focus_ins, focus_outs = 0, 0

local win = Window.new(srv, {
    title = "foco-test",
    width = 320, height = 200,
    on_focus_in  = function() focus_ins  = focus_ins  + 1 end,
    on_focus_out = function() focus_outs = focus_outs + 1 end,
})

local dock = Window.new(srv, {
    kind = "dock",
    title = "foco-dock",
    width = 200, height = 30,
    strut = { top = 30, top_start_x = 0, top_end_x = 200 },
})

local function protocols_of(w)
    local r = xcb.get_property(w.conn, w.id, w.atoms.WM_PROTOCOLS,
        4, 8)
    if not r or not r.data then return {} end
    return r.data
end

local function focused_wid()
    return xcb.get_input_focus(srv.conn)
end

srv:add_timeout(300, function()
    -- 1. WM_PROTOCOLS: top-level anuncia WM_TAKE_FOCUS, dock no.
    local protos = protocols_of(win)
    local has_take, has_del = false, false
    for _, a in ipairs(protos) do
        if a == win.atoms.WM_TAKE_FOCUS then has_take = true end
        if a == win.atoms.WM_DELETE_WINDOW then has_del = true end
    end
    check("toplevel_anuncia_take_focus", has_take)
    check("toplevel_anuncia_delete", has_del)

    local dprotos = protocols_of(dock)
    local dtake = false
    for _, a in ipairs(dprotos) do
        if a == dock.atoms.WM_TAKE_FOCUS then dtake = true end
    end
    check("dock_no_anuncia_take_focus", not dtake)

    -- 2. Sin WM EWMH: fallback directo deja el foco en la ventana.
    check("sin_ewmh_detectado", win:_ewmh_wm_present() == false)
    win:set_input_focus()
    check("fallback_enfoca_top_level", focused_wid() == tonumber(win.id))

    -- 3. Dock: no-op, el foco no cambia.
    dock:set_input_focus()
    check("dock_no_op", focused_wid() == tonumber(win.id))

    -- 4. Segunda top-level: robarle el foco dispara FocusOut en win.
    win2 = Window.new(srv, { title = "foco-test-2", width = 200, height = 150 })
    win2:set_input_focus()
end)

srv:add_timeout(1200, function()
    check("segunda_ventana_enfocada", focused_wid() == tonumber(win2.id))
    -- 5. WM_TAKE_FOCUS sintetizado hacia win (simula la entrega del WM).
    local ev = {
        window = win.id,
        type   = srv.atoms.WM_PROTOCOLS,
        format = 32,
        data   = { srv.atoms.WM_TAKE_FOCUS, 0, 0 },
    }
    xcb.send_event(srv.conn, win.id, 0, ev)
    xcb.flush(srv.conn)
end)

srv:add_timeout(1800, function()
    check("take_focus_enfoca_ventana", focused_wid() == tonumber(win.id))
    check("hooks_de_foco_disparan", focus_ins >= 1)
    check("focus_out_dispara", focus_outs >= 1)

    if failed == 0 then
        io.stderr:write("FOCO PASS\n")
        os.exit(0)
    else
        io.stderr:write(string.format("FOCO FAIL (%d)\n", failed))
        os.exit(1)
    end
end)

srv:run()
