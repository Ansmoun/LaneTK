-- spec de regresion del cache de layouts Pango con LRU (tarea K1):
-- acotado sin clear manual, y ticks de reloj (texto que cambia cada
-- tick, el caso que antes crecia indefinido) con memoria plana.
--
-- Usa un contexto de image surface: no necesita DISPLAY.
-- Uso: ./run tests/caches_lru_spec.lua
local pango = require("lib.pango")
local cairo = require("lib.cairo")
local surf = cairo.image_surface_create(200, 50)
local cr = cairo.context(surf)

-- 1) el cache no supera su presupuesto aunque se dibujen miles de textos
for i = 1, 6000 do
    pango.draw_text(cr, 0, 0, "texto " .. i, "DejaVu Sans 10")
end
local st = pango.layout_cache_stats()
assert(st.count <= st.max, ("cache %d > max %d"):format(st.count, st.max))
assert(st.evictions > 0, "debe haber desalojos LRU con 6000 textos distintos")
io.stderr:write(string.format("cache layouts: %d/%d, desalojos=%d\n",
    st.count, st.max, st.evictions))

-- 2) reuso: el segundo dibujo del mismo texto no crea layout nuevo
-- (cache lleno tras la parte 1: un texto nuevo desaloja, repetir no)
local ev0 = pango.layout_cache_stats().evictions
pango.draw_text(cr, 0, 0, "fijo", "DejaVu Sans 10")
local ev1 = pango.layout_cache_stats().evictions
pango.draw_text(cr, 0, 0, "fijo", "DejaVu Sans 10")
local ev2 = pango.layout_cache_stats().evictions
assert(ev1 - ev0 == 1, "el primer dibujo debe crear 1 layout (y desalojar si está lleno)")
assert(ev2 - ev1 == 0, "el segundo dibujo del mismo texto NO debe crear layout")

-- 3) 24h simuladas de tick de reloj: 8 Hz * 24 h = 691200 ticks; a 1k
-- ticks por muestra no corremos 691k layouts (caro) pero sí 200k textos
-- únicos, 29x el presupuesto: la memoria debe hacer meseta.
local function rss_kb()
    local f = io.open("/proc/self/statm", "r")
    if not f then return 0 end
    local kb = tonumber(f:read("*l"):match("%S+ (%S+)")) * 4
    f:close()
    return kb
end
collectgarbage("collect")
local base_rss = rss_kb()
local muestras = {}
local N = 200000
for i = 1, N do
    local min = math.floor(i / 60) % 60
    local seg = i % 60
    pango.draw_text(cr, 0, 0,
                    string.format("%02d:%02d", min, seg) .. " i" .. (i % 4096),
                    "DejaVu Sans 12")
    if i % 20000 == 0 then
        collectgarbage("collect")
        muestras[#muestras+1] = rss_kb()
    end
end
collectgarbage("collect")
local fin = rss_kb()
-- meseta: la mitad final de muestras no crece mas de 2 MB sobre la base
local crecida_fin = muestras[#muestras] - base_rss
io.stderr:write(string.format(
    "tick24h: rss base=%dKB fin=%dKB (+%dKB), muestras=%s\n",
    base_rss, fin, fin - base_rss, table.concat(muestras, ",")))
assert(crecida_fin <= 2048,
    ("la memoria no hace meseta: +%.0fKB tras %d ticks"):format(crecida_fin, N))
assert(fin - base_rss <= 4096,
    ("rss total crecio +%.0fKB: cache sin presupuesto"):format(fin - base_rss))

print("OK: caches_lru_spec (presupuesto, reuso, tick 24h con memoria plana)")
