-- spec de regresion de texto dinamico (tarea K3): un reloj/telemetría
-- que cambia de texto en cada frame NO debe crear layouts nuevos tras
-- el primero. Uso: ./run tests/dynamic_text_spec.lua
local pango = require("lib.pango")
local cairo = require("lib.cairo")
local surf = cairo.image_surface_create(300, 60)
local cr = cairo.context(surf)

pango.clear_dynamic_cache()

-- 10 "frames" de un reloj (texto distinto cada frame, mismo slot)
for i = 1, 10 do
    pango.draw_text_dynamic(cr, 0, 0, "clock",
        string.format("%02d:%02d:%02d", 10, i % 60, 0), "DejaVu Sans 14")
end
local creados = pango._stat_dynamic_layouts
assert(creados == 1,
    ("10 frames de reloj deben crear 1 layout, no %d"):format(creados))

-- mismo formato, distinto slot: 1 layout más
pango.draw_text_dynamic(cr, 0, 20, "cpu", "12%", "DejaVu Sans 14")
creados = pango._stat_dynamic_layouts
assert(creados == 2, "slot distinto = layout propio")

-- cambiar fuente del slot: se recrea (formato es parte de la identidad)
pango.draw_text_dynamic(cr, 0, 40, "clock", "00:00:00", "DejaVu Sans 12")
creados = pango._stat_dynamic_layouts
assert(creados == 3, "cambio de fuente recrea el layout del slot")

-- clear deja el contador en 0 y la siguiente serie recrea 1
pango.clear_dynamic_cache()
assert(pango._stat_dynamic_layouts == 0, "clear reinicia el contador")
pango.draw_text_dynamic(cr, 0, 0, "clock", "23:59:59", "DejaVu Sans 14")
assert(pango._stat_dynamic_layouts == 1, "tras clear, primer frame crea 1")

-- el cache estático de draw_text NO debe llenarse con texto dinámico
local st = pango.layout_cache_stats()
local ev0 = st.evictions
for i = 1, 200 do
    pango.draw_text_dynamic(cr, 0, 0, "tick",
        "t" .. i, "DejaVu Sans 14")
end
local st2 = pango.layout_cache_stats()
assert(st2.evictions == ev0,
    "texto dinámico no debe tocar el cache de layouts estáticos")

print("OK: dynamic_text_spec (1 layout por slot, reuso, sin tocar cache estático)")
