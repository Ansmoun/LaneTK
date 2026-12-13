-- tests/images_spec.lua — specs del módulo de imágenes unificado (B1).
-- LRU puro + decodificación real (PNG generado con cairo; SVG si hay
-- libresvg). Sin X11: las surfaces de cairo son image surfaces.
-- Uso: luajit tests/images_spec.lua

local images = require("lib.images")
local ffi = require("bindings.cdef.cairo")
local cairo = ffi.load("libcairo.so.2")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)"):format(tostring(b), tostring(a), ctx or "")) end
end

-- ── LRU puro ─────────────────────────────────────────────────────

spec("lru: put/get básico", function()
    local l = images.lru_new(1000)
    l:put("a", "VA", 100)
    eq(l:get("a"), "VA")
    local s = l:stats()
    eq(s.entries, 1); eq(s.bytes, 100); eq(s.hits, 1)
end)

spec("lru: miss cuenta y devuelve nil", function()
    local l = images.lru_new(1000)
    eq(l:get("x"), nil)
    eq(l:stats().misses, 1)
end)

spec("lru: expulsa la más vieja al superar el presupuesto", function()
    local l = images.lru_new(250)
    l:put("a", 1, 100)
    l:put("b", 2, 100)
    l:get("a")          -- a pasa a MRU
    l:put("c", 3, 100)  -- expulsa b (LRU)
    eq(l:get("b"), nil)
    assert(l:get("a"), "a sobrevive")
    assert(l:get("c"), "c sobrevive")
    eq(l:stats().evictions, 1)
end)

spec("lru: put repetido reemplaza sin duplicar bytes", function()
    local l = images.lru_new(1000)
    l:put("a", 1, 100)
    l:put("a", 2, 150)
    local s = l:stats()
    eq(s.entries, 1); eq(s.bytes, 150)
    eq(l:get("a"), 2)
end)

spec("lru: entrada mayor que el presupuesto no se cachea", function()
    local l = images.lru_new(100)
    local ok = l:put("grande", 1, 500)
    eq(ok, false)
    eq(l:stats().entries, 0)
end)

spec("lru: remove libera bytes", function()
    local l = images.lru_new(1000)
    l:put("a", 1, 100)
    l:remove("a")
    eq(l:stats().bytes, 0)
    eq(l:get("a"), nil)
end)

spec("lru: nunca expulsa la entrada recién puesta", function()
    local l = images.lru_new(100)
    l:put("a", 1, 90)
    l:put("b", 2, 90)   -- a expulsada; b queda (used=90)
    assert(l:get("b"), "la recién puesta sobrevive")
end)

-- ── decodificación real ──────────────────────────────────────────

local TMP = os.getenv("TMPDIR") or "/tmp"
local png_path = TMP .. "/images_spec_test.png"

spec("fixture: PNG generado con cairo", function()
    local surf = cairo.cairo_image_surface_create(0, 64, 32)  -- 0 = ARGB32
    local st = cairo.cairo_surface_write_to_png(surf, png_path)
    eq(st, 0, "write_to_png status")
    cairo.cairo_surface_destroy(surf)
end)

spec("info: cabecera sin decodificar", function()
    local info = images.info(png_path)
    eq(info.width, 64); eq(info.height, 32)
end)

spec("metadata: dimensiones + tamaño + chunks", function()
    local m = images.metadata(png_path)
    eq(m.width, 64); eq(m.height, 32)
    assert(m.size and m.size > 0, "tamaño en disco")
end)

spec("decode: surface ARGB32 con dimensiones correctas", function()
    local surf = images.decode(png_path)
    assert(surf, "decode devolvió nil")
    eq(cairo.cairo_image_surface_get_width(surf), 64)
    eq(cairo.cairo_image_surface_get_height(surf), 32)
    cairo.cairo_surface_destroy(surf)
end)

spec("decode_scaled: encaja en el tamaño pedido", function()
    local surf = images.decode_scaled(png_path, 32, 32)
    assert(surf)
    local w = cairo.cairo_image_surface_get_width(surf)
    local h = cairo.cairo_image_surface_get_height(surf)
    assert(w <= 32 and h <= 32, "escala respetada: " .. w .. "x" .. h)
    cairo.cairo_surface_destroy(surf)
end)

spec("surface: cache LRU en memoria (hit tras el primer put)", function()
    images.configure({ budget_bytes = 1 * 1024 * 1024 })
    local s1 = images.surface(png_path, 16, 16)
    assert(s1)
    local before = images.stats().misses
    local s2 = images.surface(png_path, 16, 16)
    assert(s2)
    eq(images.stats().misses, before, "segunda llamada: sin miss nuevo")
    eq(images.stats().hits > 0, true, "hay hits")
end)

spec("surface: presupuesto evicta entradas viejas", function()
    images.configure({ budget_bytes = 20 * 1024 })  -- ~2 miniaturas de 64x32
    images.surface(png_path, 64, 64)
    images.surface(png_path, 63, 63)
    images.surface(png_path, 62, 62)  -- expulsa la primera
    local s = images.stats()
    assert(s.evictions >= 1, "hubo expulsiones")
    assert(s.bytes <= s.budget, "bytes bajo presupuesto: " .. s.bytes)
end)

-- Regresión de la fuga medida (375 MB en 120 decodes): _free_value
-- llamaba a una función inexistente dentro de un pcall y NINGUNA
-- surface evictada se destruía. Con refcount determinista: si el LRU
-- destruyó su referencia, la nuestra es la única que queda.
pcall(function()
    ffi.cdef[[
        cairo_surface_t *cairo_surface_reference(cairo_surface_t *surface);
        int cairo_surface_get_reference_count(cairo_surface_t *surface);
    ]]
end)
spec("regresión: la evicción del LRU destruye la surface", function()
    local lru = images.lru_new(12 * 1024)  -- el fixture es 64x32: 8 KB por entrada
    local s1 = images.surface(png_path, 64, 64, { lru = lru })
    assert(s1, "decodifica")
    cairo.cairo_surface_reference(s1)
    eq(cairo.cairo_surface_get_reference_count(s1), 2, "LRU + sonda")
    images.surface(png_path, 63, 63, { lru = lru })
    assert(lru:stats().evictions >= 1, "hubo evicción")
    eq(cairo.cairo_surface_get_reference_count(s1), 1, "el LRU destruyó su referencia")
    cairo.cairo_surface_destroy(s1)
end)

spec("decode: error claro con archivo inexistente", function()
    local surf, err = images.decode("/tmp/no-existe-abc123.png")
    eq(surf, nil)
    assert(err, "hay mensaje de error")
end)

local skipped = 0
local function skip(name, why)
    skipped = skipped + 1
    print(("skip %s (%s)"):format(name, why))
end

spec("svg: decodifica si hay libresvg", function()
    -- La sonda es un decode real, no pcall(require): un stub de
    -- libresvg que carga pero no parsea (error 101) debe contar como
    -- no disponible, no como fallo del spec.
    local ok_svg, svg = pcall(require, "lib.svg")
    local probe = TMP .. "/images_spec_probe.svg"
    local pf = io.open(probe, "w")
    pf:write('<svg xmlns="http://www.w3.org/2000/svg" width="4" height="4"><rect width="4" height="4"/></svg>')
    pf:close()
    if not ok_svg or not images.decode_scaled(probe, 4, 4) then
        skip("svg", "libresvg no disponible en este entorno; API PNG/gdk verificada")
        return
    end
    local svg_path = TMP .. "/images_spec_test.svg"
    local f = io.open(svg_path, "w")
    f:write('<svg xmlns="http://www.w3.org/2000/svg" width="40" height="20"><rect width="40" height="20" fill="#2ecc40"/></svg>')
    f:close()
    local info = images.info(svg_path)
    eq(info.width, 40); eq(info.height, 20)
    local surf = images.decode_scaled(svg_path, 20, 10)
    assert(surf, "svg decodifica")
    cairo.cairo_surface_destroy(surf)
end)

print(("images_spec: %d ok, %d fallan, %d omitidos"):format(passed, failed, skipped))
if failed > 0 then os.exit(1) end
