-- Bench del event loop: mide iteraciones, draws, timers y CPU por fase.
-- Fase A (idle): ventana mapeada, sin timers. El loop debe quedar
--   bloqueado en poll: iteraciones ~ 1, draws 0.
-- Fase B (timer 10 Hz): timer que daña un rect pequeño. Draws ~ 10/s.
-- Fase C (daño continuo 33 ms): similar a un widget de telemetría vivo.
--
-- Uso (X11 headless, ver AGENTS.md):
--   LANETK_LOG=error ./run examples/bench-eventloop.lua
-- Salida: lineas BENCH clave=valor en stderr, una por fase.

local Server = require("lib.server")
local Window = require("lib.window")
local cairo  = require("lib.cairo")
local timer  = require("lib.timer")
local ffi    = require("ffi")

-- CPU del proceso con precision ns (los ticks de /proc son de 10ms).
local ts = ffi.new("struct timespec")
local function cpu_ms()
    ffi.C.clock_gettime(2, ts)  -- CLOCK_PROCESS_CPUTIME_ID
    return tonumber(ts.tv_sec) * 1000 + tonumber(ts.tv_nsec) / 1e6
end
local draw_cpu_ms = 0

local srv, win
local t0, iters0, draws0, timers0, cpu0

local function report(name, t0, iters0, draws0, timers0)
    local iters = srv._stat_iters - iters0
    -- Renders reales (draw() que llegó a renderizar), no invocaciones:
    -- un draw() que sale por early-return no es trabajo de render.
    local draws = (win._stat_draws or win._bench_draws or 0) - draws0
    local fires = (srv._stat_timer_fires or 0) - timers0
    local wall = timer.now_ms() - t0
    local cpu = cpu_ms() - cpu0
    io.stderr:write(string.format(
        "BENCH fase=%s wall_ms=%d iters=%d draws=%d timer_fires=%d cpu_ms=%.1f draw_cpu_ms=%.1f iters_per_s=%.1f cpu_per_iter_us=%.1f\n",
        name, wall, iters, draws, fires, cpu, draw_cpu_ms, iters * 1000 / wall,
        iters > 0 and (cpu * 1000 / iters) or 0))
end

srv = Server.new()
local frame = 0

win = Window.new(srv, {
    title = "bench",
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

local realdraw = win.draw
win.draw = function(s)
    s._bench_draws = (s._bench_draws or 0) + 1
    local c0 = os.clock()
    realdraw(s)
    draw_cpu_ms = draw_cpu_ms + (os.clock() - c0) * 1000
end

local phase = "A"

local function mark()
    t0, iters0 = timer.now_ms(), srv._stat_iters
    draws0 = win._stat_draws or win._bench_draws or 0
    timers0 = srv._stat_timer_fires or 0
    cpu0 = cpu_ms()
end

local timerB, timerC

srv:add_timeout(1500, function()
    mark()
end)
srv:add_timeout(4500, function()
    report("A-idle", t0, iters0, draws0, timers0)
    phase = "B"
    mark()
    timerB = srv:add_timer(100, function()
        frame = frame + 1
        win:add_damage(20, 260, 380, 300)
    end)
end)
srv:add_timeout(7500, function()
    report("B-timer10hz", t0, iters0, draws0, timers0)
    phase = "C"
    mark()
    timerB:cancel()
    timerC = srv:add_timer(33, function()
        frame = frame + 1
        win:add_damage(20, 260, 380, 300)
    end)
end)
srv:add_timeout(10500, function()
    report("C-damage30hz", t0, iters0, draws0, timers0)
    timerC:cancel()
    srv:stop()
end)

srv:run()
