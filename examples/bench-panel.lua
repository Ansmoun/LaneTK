-- Bench de panel realista: grid tipo "Recursos" (rings, sparks, KV,
-- BarRow, Rows, Pills) con actualizaciones rotando a 30 Hz. Mide el
-- coste por frame del draw de widgets con texto (pango) + cairo.
-- Uso (X11 headless, ver AGENTS.md):
--   LANETK_LOG=error timeout 30 ./run examples/bench-panel.lua

local Server = require("lib.server")
local Window = require("lib.window")
local cairo  = require("lib.cairo")
local timer  = require("lib.timer")
local ffi    = require("ffi")
local W      = require("lib.widgets")

local srv, win

local ts = ffi.new("struct timespec")
local function cpu_ms()
    ffi.C.clock_gettime(2, ts)  -- CLOCK_PROCESS_CPUTIME_ID
    return tonumber(ts.tv_sec) * 1000 + tonumber(ts.tv_nsec) / 1e6
end
local draw_cpu_ms = 0
local draw_ts = ffi.new("struct timespec")
local function draw_cpu_stamp()
    ffi.C.clock_gettime(2, draw_ts)
    return tonumber(draw_ts.tv_sec) * 1000 + tonumber(draw_ts.tv_nsec) / 1e6
end

local function report(name, t0, iters0, draws0, cpu0)
    local iters = srv._stat_iters - iters0
    local draws = (win._bench_draws or 0) - draws0
    local wall = timer.now_ms() - t0
    local cpu = cpu_ms() - cpu0
    io.stderr:write(string.format(
        "BENCH fase=%s wall_ms=%d iters=%d draws=%d full_draws=%d relayouts=%d cpu_ms=%.1f draw_cpu_ms=%.1f cpu_por_frame_us=%.1f\n",
        name, wall, iters, draws,
        (win._stat_full_draws or 0), (win._stat_relayouts or 0),
        cpu, draw_cpu_ms,
        draws > 0 and (cpu * 1000 / draws) or 0))
end

srv = Server.new()
local phase = 0
local mode = "ring"

local ring_cpu = W.Ring.new { title = "CPU", max = 100 }
local ring_ram = W.Ring.new { title = "RAM", max = 100 }
local spark_red = W.Spark.new { title = "RED ↓" }
local spark_net = W.Spark.new { title = "RED ↑" }
local kv = W.KV.new {
    rows = {
        { id = "host", k = "Host" },
        { id = "up",   k = "Uptime" },
        { id = "bat",  k = "Batería" },
        { id = "load", k = "Load" },
    },
}
local motors = W.Motors.new {
    rows = {
        { id = "cpu", label = "CPU" },
        { id = "ram", label = "RAM" },
        { id = "tmp", label = "TMP" },
    },
}
local rows = W.Rows.new {
    group_width = 44, name_width = 110, value_width = 70,
    rows = {
        { id = "t1", group = "CPU", name = "Package" },
        { id = "t2", group = "CPU", name = "Core 0" },
        { id = "t3", group = "SSD", name = "Temp" },
        { id = "t4", group = "FAN", name = "RPM" },
        { id = "t5", group = "GPU", name = "Temp" },
        { id = "t6", group = "MB",  name = "Temp" },
    },
}

local function card(title, content, h)
    return W.Card.new {
        title = title, content = content, padding = 10,
        bg = { 0.14, 0.14, 0.18 }, border = { 0.28, 0.28, 0.34 },
    }, h
end

local c1 = card("Procesador", ring_cpu)
local c2 = card("Memoria", ring_ram)
local c3 = card("Red", W.Group.new {
    orientation = "horizontal", spacing = 8,
    children = { spark_red, spark_net },
})
local c4 = card("Sistema", kv)
local c5 = card("Barras", motors)
local c6 = card("Sensores", rows)

local top = W.Group.new {
    orientation = "horizontal", spacing = 10,
    children = { c1, c2, c3 },
}
local mid = W.Group.new {
    orientation = "horizontal", spacing = 10,
    children = { c4, c5 },
}
local root = W.Group.new {
    orientation = "vertical", spacing = 10, padding = 12,
    children = { top, mid, c6 },
}

win = Window.new(srv, {
    title = "bench-panel",
    app_name = "lanetk", class_name = "LtkBenchPanel",
    width = 900, height = 620,
    x = 20, y = 20,
    on_draw = function(cr, w, h)
        cairo.set_rgb(cr, 0.10, 0.10, 0.13)
        cairo.paint(cr)
    end,
})
win:set_root(root)

local realdraw = win.draw
win.draw = function(s)
    s._bench_draws = (s._bench_draws or 0) + 1
    local c0 = draw_cpu_stamp()
    realdraw(s)
    draw_cpu_ms = draw_cpu_ms + (draw_cpu_stamp() - c0)
end

local t0, iters0, draws0, cpu0
local function mark()
    t0 = timer.now_ms()
    iters0, draws0 = srv._stat_iters, win._bench_draws or 0
    cpu0 = cpu_ms()
    draw_cpu_ms = 0
end

srv:add_timeout(1500, function() mark() end)
srv:add_timeout(5500, function()
    report("panel-idle", t0, iters0, draws0, cpu0)
    mark()
    srv:add_timer(33, function()
        phase = phase + 1
        local s = math.sin(phase * 0.1)
        if mode == "ring" then
            ring_cpu:set_value(50 + 30 * s, string.format("%d%%", math.floor(50 + 30 * s)))
        elseif mode == "spark" then
            spark_red:push(math.abs(s))
            spark_net:push(math.abs(math.cos(phase * 0.13)))
        else
            rows:set("t1", 60 + 10 * s, "%d C")
            rows:set("t2", 55 + 8 * s, "%d C")
            motors:set("cpu", 0.5 + 0.3 * s)
        end
    end)
end)
srv:add_timeout(9500, function()
    report("panel-ring", t0, iters0, draws0, cpu0)
    mark(); mode = "spark"
end)
srv:add_timeout(13500, function()
    report("panel-spark", t0, iters0, draws0, cpu0)
    mark(); mode = "texto"
end)
srv:add_timeout(17500, function()
    report("panel-texto", t0, iters0, draws0, cpu0)
    srv:stop()
end)

srv:run()
