-- Soak de estabilidad del event loop: caza de crashes, hangs y fugas.
-- Escenarios deterministas (sin XTEST, regla AGENTS.md):
--   1. churn de ventanas child (crear/cerrar rapido)
--   2. churn de timers (miles de add/cancel)
--   3. tormenta de resizes via xcb_configure_window (ConfigureNotify)
--   4. rafagas de damage (100+ rects por frame, caso MotionNotify)
-- Cada fase reporta SOAK clave=valor. Al final: PASS/FAIL con umbrales
-- de fugas (fds y RSS). Exit 0 = verde, 1 = fallo.
--
-- Uso (X11 headless, ver AGENTS.md):
--   LANETK_LOG=error timeout 120 ./run tools/soak.lua
--   SOAK_SECS=... no: las fases son de trabajo fijo, no de tiempo.
--   SOAK_SCALE=N multiplica el trabajo de cada fase (N=10 simula una
--   sesion larga: 1500 ventanas, 30k timers, 1200 resizes, 600 rafagas).

local Server = require("lib.server")
local Window = require("lib.window")
local cairo  = require("lib.cairo")
local xcb    = require("lib.xcb")
local ffi    = require("ffi")

local srv = Server.new()

local SCALE = tonumber(os.getenv("SOAK_SCALE") or "1")

local function rss_kb()
    local f = io.open("/proc/self/statm", "r")
    if not f then return 0 end
    local resident = tonumber(f:read("*l"):match("%S+ (%S+)"))
    f:close()
    return resident * 4
end

local function fd_count()
    local p = io.popen("ls /proc/self/fd 2>/dev/null | wc -l")
    local n = tonumber(p:read("*l")) or 0
    p:close()
    return n
end

local phase_errs = 0
local phases = {}

local function run_phase(name, fn)
    local fd0, rss0 = fd_count(), rss_kb()
    local gc0 = collectgarbage("count")
    local ok, err = pcall(fn)
    if not ok then phase_errs = phase_errs + 1 end
    collectgarbage("collect")
    local fd1, rss1 = fd_count(), rss_kb()
    phases[#phases + 1] = {
        name = name, ok = ok, err = err,
        fds0 = fd0, fds1 = fd1, rss0 = rss0, rss1 = rss1,
        gc0 = gc0, gc1 = collectgarbage("count"),
        iters0 = srv._stat_iters or 0,
    }
    io.stderr:write(string.format(
        "SOAK fase=%s ok=%s fds=%d->%d rss_kb=%d->%d lua_kb=%.0f->%.0f\n",
        name, tostring(ok), fd0, fd1, rss0, rss1, gc0, collectgarbage("count")))
    if not ok then
        io.stderr:write("SOAK error fase=" .. name .. ": " .. tostring(err) .. "\n")
    end
end

local frame = 0
local win = Window.new(srv, {
    title = "soak",
    width = 400, height = 300,
    x = 40, y = 40,
    on_draw = function(cr, cw, ch)
        cairo.set_rgb(cr, 0.10, 0.10, 0.13)
        cairo.paint(cr)
        cairo.set_rgb(cr, 0.20, 0.75, 0.40)
        cairo.rectangle(cr, 20, ch - 40, (frame % 60) * (cw - 40) / 60, 24)
        cairo.fill(cr)
    end,
})

-- 1. Churn de ventanas child: crear/cerrar 150 veces.
run_phase("window-churn", function()
    for i = 1, 150 * SCALE do
        local c = Window.new(srv, {
            kind = "child",
            parent_window = win,
            width = 100, height = 80,
            x = 10 + (i % 50), y = 10 + (i % 40),
            on_draw = function(cr)
                cairo.set_rgb(cr, 0.3, 0.3, 0.4)
                cairo.paint(cr)
            end,
        })
        if i % 3 == 0 then c:draw() end
        c:close("soak")
    end
end)

-- 2. Churn de timers: 2000 periodicos creados+cancelados y 1000 one-shot.
run_phase("timer-churn", function()
    local handles = {}
    for i = 1, 2000 * SCALE do
        handles[i] = srv:add_timer(1000 + i, function() end)
    end
    for i = 1, 2000 * SCALE do
        handles[i]:cancel()
    end
    for i = 1, 1000 * SCALE do
        srv:add_timeout(1 + (i % 5), function() frame = frame + 1 end)
    end
    -- Espera activa acotada: dejar disparar los one-shot.
    local deadline = require("lib.timer").now_ms() + 2000
    while require("lib.timer").now_ms() < deadline do
        srv:_run_timers()
    end
    local left = 0
    for _ in pairs(srv.timers) do left = left + 1 end
    assert(left == 0, "quedaron " .. left .. " timers sin cancelar")
end)

-- 3. Tormenta de resizes: 120 resizes 400x300 <-> 640x480.
--    Cada uno dispara ConfigureNotify -> recreacion de surfaces + full draw.
run_phase("resize-storm", function()
    for i = 1, 120 * SCALE do
        local w = (i % 2 == 0) and 640 or 400
        local h = (i % 2 == 0) and 480 or 300
        xcb.configure_window(srv.conn, win.id,
            xcb.CONFIG.Width + xcb.CONFIG.Height,
            { width = w, height = h })
        srv:_process_events()
        win:draw()
    end
end)

-- 4. Rafagas de damage: 60 frames con 120 rects cada una (caso
--    MotionNotify: 100+ rects pequenos por frame sin full redraw).
run_phase("damage-burst", function()
    for i = 1, 60 * SCALE do
        for j = 1, 120 do
            win:add_damage(j * 3, j * 2, j * 3 + 8, j * 2 + 6)
        end
        win:draw()
    end
end)

-- Veredicto: todas las fases ok + umbrales de fuga por fase.
local fail = phase_errs > 0
for _, p in ipairs(phases) do
    if not p.ok then fail = true end
    if p.fds1 - p.fds0 > 2 then
        fail = true
        io.stderr:write(string.format(
            "SOAK FUGA fds fase=%s +%d\n", p.name, p.fds1 - p.fds0))
    end
    if p.rss1 - p.rss0 > 15000 then
        fail = true
        io.stderr:write(string.format(
            "SOAK FUGA rss fase=%s +%d kB\n", p.name, p.rss1 - p.rss0))
    end
end

io.stderr:write(fail and "SOAK PASS=0\n" or "SOAK PASS=1\n")
srv:stop()
os.exit(fail and 1 or 0)
