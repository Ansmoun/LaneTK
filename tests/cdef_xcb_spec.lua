-- spec de regresion: toda funcion xcb_* usada via xcb_core.<fn> en
-- src/lib/xcb.lua debe estar declarada en bindings/cdef/xcb.lua.
-- Origen: xcb_wait_for_event se usaba (src/lib/xcb.lua:348) sin declaracion
-- (bindings/cdef/xcb.lua) -> "missing declaration for symbol" al primer
-- wait_event; detectado ejecutando examples/01-window.lua en Xvfb :97.
local ffi_ok, cdef = pcall(require, "bindings.cdef.xcb")
if not ffi_ok then
    print("SKIP: cdef xcb no carga sin FFI/X11 disponible")
    return
end

local ruta_src = arg and arg[0]
local base = (ruta_src and ruta_src:match("^(.*)tests/")) or "./"
local function leer(r)
    local f = io.open(base .. r, "r")
    if not f then f = io.open(r, "r") end
    if not f then error("no puedo abrir " .. r) end
    local t = f:read("*a")
    f:close()
    return t
end

local src = leer("src/lib/xcb.lua")
local cab = leer("bindings/cdef/xcb.lua")

local usadas, n = {}, 0
for fn in src:gmatch("xcb_core%.(xcb_[a-zA-Z0-9_]+)") do
    if not usadas[fn] then
        usadas[fn] = true
        n = n + 1
        assert(cab:find(fn .. "%s*%(", 1, false) or cab:match(fn .. "%s*%("),
            ("'%s' se usa en src/lib/xcb.lua pero NO esta declarada en bindings/cdef/xcb.lua"):format(fn))
    end
end
assert(n >= 10, ("demasiado pocas funciones verificadas (%d): la expresion dejo de casar"):format(n))
print(("OK: %d funciones xcb_core.* declaradas en cdef"):format(n))
