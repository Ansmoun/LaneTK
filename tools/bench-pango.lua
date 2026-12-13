-- Micro-bench de pango: coste de measure() y draw_text() cacheado.
-- No necesita X11 (usa image surfaces). Uso:
--   ./run tools/bench-pango.lua

local pango = require("lib.pango")
local cairo = require("lib.cairo")
local ffi   = require("ffi")
require("bindings.cdef.time")

local ts = ffi.new("struct timespec")
local function now_us()
    ffi.C.clock_gettime(1, ts)  -- CLOCK_MONOTONIC
    return tonumber(ts.tv_sec) * 1e6 + tonumber(ts.tv_nsec) / 1e3
end

local function bench(name, n, fn)
    local t0 = now_us()
    fn(n)
    local dt = (now_us() - t0) / n
    io.stderr:write(string.format("PBENCH caso=%s n=%d us_por_llamada=%.1f\n",
        name, n, dt))
end

local surface = cairo.image_surface_create(400, 100, cairo.FORMAT.RGB24)
local cr = cairo.context(surface)

local textos = {}
for i = 1, 50 do textos[i] = "elemento " .. i .. " — texto de prueba" end

bench("measure_unico_repetido", 2000, function(n)
    for i = 1, n do pango.measure("texto fijo", "DejaVu Sans 12") end
end)

bench("measure_50_textos_rotando", 2000, function(n)
    for i = 1, n do pango.measure(textos[(i % 50) + 1], "DejaVu Sans 12") end
end)

bench("draw_text_cacheado", 2000, function(n)
    cairo.set_rgb(cr, 0.1, 0.1, 0.13)
    cairo.paint(cr)
    for i = 1, n do
        pango.draw_text(cr, 5, 5, "label estatico", "DejaVu Sans 12",
            { r = 1, g = 1, b = 1 })
    end
    cairo.flush_surface(surface)
end)

bench("draw_text_50_textos_rotando", 2000, function(n)
    cairo.set_rgb(cr, 0.1, 0.1, 0.13)
    cairo.paint(cr)
    for i = 1, n do
        pango.draw_text(cr, 5, 5, textos[(i % 50) + 1], "DejaVu Sans 12",
            { r = 1, g = 1, b = 1 })
    end
    cairo.flush_surface(surface)
end)

cairo.destroy_context(cr)
cairo.destroy_surface(surface)
