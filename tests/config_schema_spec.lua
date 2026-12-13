-- spec de regresion del schema de lib.config (tarea L2):
-- defaults de las secciones compartidas, validación con caída a
-- default (un typo del usuario no rompe el arranque) y roundtrip
-- write -> load.
--
-- Uso: LANE_DESKTOP_CONFIG=/tmp/lane-spec-config/desktop.lua ./run tests/config_schema_spec.lua
local config = require("lib.config")

local tmp = os.getenv("LANE_DESKTOP_CONFIG")
assert(tmp and tmp ~= "", "esta spec requiere LANE_DESKTOP_CONFIG apuntando a un .lua")
os.execute("rm -rf /tmp/lane-spec-config && mkdir -p /tmp/lane-spec-config")

local function escribir(texto)
    local f = io.open(tmp, "w")
    f:write(texto)
    f:close()
end

-- 1) sin archivo: DEFAULTS con las secciones compartidas presentes
os.remove(tmp)
config.reload()
local c = config.load()
assert(c.screenshot.rec.quality == "mid" and c.screenshot.rec.crf == 23,
    "defaults de screenshot.rec")
assert(c.bar.enabled == true and c.apps.terminal == "laneter",
    "defaults de bar/apps")
assert(c.theme ~= nil and c.session ~= nil and c.keys ~= nil,
    "secciones compartidas presentes")

-- 2) tipos invalidos: caen al default con warning, no rompen
escribir([[
return {
  bar = { enabled = "si", height = "alto" },
  screenshot = { rec = { crf = "mucho" } },
  apps = { terminal = 42 },
}
]])
config.reload()
c = config.load()
assert(c.bar.enabled == true, "bar.enabled booleano invalido -> default")
assert(c.bar.height == nil, "bar.height no-numerico -> default nil")
assert(c.screenshot.rec.crf == 23, "crf no-numerico -> default")
assert(c.apps.terminal == "laneter", "terminal no-string -> default")

-- 3) valores validos: se aplican
escribir([[
return {
  bar = { enabled = false, height = 42 },
  screenshot = { rec = { quality = "high", crf = 18 } },
  apps = { terminal = "foot" },
}
]])
config.reload()
c = config.load()
assert(c.bar.enabled == false and c.bar.height == 42)
assert(c.screenshot.rec.quality == "high" and c.screenshot.rec.crf == 18)
assert(c.apps.terminal == "foot")

-- 4) roundtrip write -> load (persistencia atomica en el archivo user)
assert(config.write("screenshot.rec.crf", 28))
c = config.reload()
assert(c.screenshot.rec.crf == 28, "write persiste y load lo ve")

-- 5) archivo roto (sintaxis lua): defaults, sin crash
escribir("return { bar = { enabled = <<< roto >>> } }")
config.reload()
c = config.load()
assert(c.bar.enabled == true, "archivo roto -> defaults")

print("OK: config_schema_spec (defaults, validacion, apply, roundtrip, archivo roto)")
