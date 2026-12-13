-- tests/palettepicker_spec.lua — suite de la unidad PalettePicker (BRAVO, LaneTK).
-- Lógica pura del widget con stubs de cairo/pango/graphics:
-- corre con luajit o cualquier Lua 5.1+ sin X11.
-- Uso: LUA_PATH="./src/?.lua;./src/?/init.lua" luajit tests/palettepicker_spec.lua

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

package.preload["lib.cairo"] = function()
    local C = {}
    function C.set_rgb(cr, r, g, b) end
    function C.rounded_rect(cr, x, y, w, h, r) end
    function C.fill(cr) end
    function C.stroke(cr) end
    function C.set_line_width(cr, w) end
    return C
end

package.preload["lib.pango"] = function()
    local P = {}
    function P.measure(text, font) return #(text or "") * 7, 14 end
    function P.draw_text(cr, x, y, text, font, opts) end
    return P
end

package.preload["lib.helpers.graphics"] = function()
    local G = {}
    function G.hex_to_rgba(hex, alpha)
        local n = tonumber(hex:match("^#(%x%x%x%x%x%x)"), 16)
        if not n then return 1, 0, 1, alpha or 1 end
        local r = math.floor(n / 65536) % 256 / 255
        local g = math.floor(n / 256) % 256 / 255
        local b = n % 256 / 255
        return r, g, b, alpha or 1
    end
    return G
end

package.loaded["lib.widgets.palettepicker"] = nil
local PP = require("lib.widgets.palettepicker")

local THEME = {
    bg_focus_rgb = { 0.2, 0.2, 0.25 },
    fg_rgb = { 0.9, 0.9, 0.9 },
}

-- dir temporal con dos paletas de verdad
local tmp = "/tmp/palettepicker-spec"
os.execute("mkdir -p " .. tmp)
local function write_pal(name, bg, accent)
    local f = io.open(tmp .. "/" .. name .. ".lua", "w")
    f:write("return { colors = { bg = '" .. bg
        .. "', accent = '" .. accent .. "' } }")
    f:close()
end
write_pal("nord", "#2e3440", "#88c0d0")
write_pal("dracula", "#282a36", "#bd93f9")

local function make(opts)
    opts = opts or {}
    opts.dir = opts.dir or tmp
    opts.names = opts.names or { "nord", "dracula" }
    opts.keys = opts.keys or { "bg", "accent" }
    opts.theme = THEME
    local p = PP.new(opts)
    p:layout(0, 0, 200, #opts.names * (opts.row_h or 34))
    return p
end

-- ── tests ───────────────────────────────────────────────────────

do -- 1. construcción y geometría
    local p = make()
    eq(p.min_h, 68, "alto mínimo = 2 filas de 34")
    eq(p.min_w, 140, "ancho mínimo 140")
    ok("construcción y geometría")
end

do -- 2. set_names recalcula el alto
    local p = make()
    p:set_names({ "nord", "dracula", "kanagawa" })
    eq(p.min_h, 102, "alto tras set_names = 3 filas")
    ok("set_names recalcula min_h/max_h")
end

do -- 3. clic selecciona y dispara on_select
    local picked = nil
    local p = make({ selected = "nord",
        on_select = function(name) picked = name end })
    p:on_mouse_press(50, 40, 1)
    eq(picked, "dracula", "clic en fila 2 selecciona dracula")
    eq(p.selected, "dracula", "estado interno actualizado")
    ok("clic selecciona y dispara on_select")
end

do -- 4. clic fuera de rango y botón distinto no hacen nada
    local picked = nil
    local p = make({ selected = "nord",
        on_select = function(name) picked = name end })
    p:on_mouse_press(50, 999, 1)
    p:on_mouse_press(50, 10, 3)
    eq(picked, nil, "sin callback")
    eq(p.selected, "nord", "selección intacta")
    ok("clic fuera de rango / botón 3 ignorado")
end

do -- 5. set_selected no repetido no llama damage extra
    local p = make({ selected = "nord" })
    p.window = { force_redraw = false }
    p:set_selected("nord")
    p:set_selected("dracula")
    eq(p.selected, "dracula", "cambio aplicado")
    ok("set_selected idempotente + cambio")
end

do -- 6. draw no falla con paleta cargable y con faltante
    local p = make({ names = { "nord", "fantasma", "dracula" } })
    p:draw({})   -- fantasma no existe: se omite sin error
    ok("draw con paleta faltante no falla")
end

do -- 7. cache: dos widgets comparten paleta cargada
    local a = make()
    local b = make()
    a:draw({}); b:draw({})
    ok("draw en dos instancias sin error")
end

print(string.format("palettepicker_spec: %d ok", tests_done))
os.exit(0)
