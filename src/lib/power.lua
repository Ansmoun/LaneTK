-- lib/power.lua — modos de energía.
--
-- Modelo de datos en ~/.config/lane/power-modes.lua:
--   return {
--     active = "balanceado",
--     modes = {
--       { id, name, description,
--         governor,      -- "schedutil" | "performance" | "powersave"
--         min_perf_pct,  -- 0-100 (intel_pstate/min_perf_pct)
--         max_perf_pct,  -- 0-100 (intel_pstate/max_perf_pct)
--         no_turbo,      -- 0 | 1   (intel_pstate/no_turbo)
--         script,        -- path opcional de script a correr como root
--       },
--     },
--   }
--
-- API:
--   M.load()              -- lee o crea el config default, devuelve tabla
--   M.save(cfg)           -- escribe el config
--   M.apply(cfg, id, pw, on_done)
--                         -- invoca lane-power-apply via sudo
--                         -- on_done(ok, err)
--   M.detect()            -- lee el estado actual del sistema
--   M.read_state()        -- atajo: M.detect()
--
-- El helper lane-power-apply corre como root y solo hace los writes
-- a /sys. La app le pasa la config del modo por argv.

local log = require("lib.log")
local timer = require("lib.timer")

local M = {}

local HOME = os.getenv("HOME") or "/tmp"

-- Orden: LANE_POWER_CONFIG (override) > ~/.config/lane/power-modes.lua
function M.config_path()
  return os.getenv("LANE_POWER_CONFIG")
      or (HOME .. "/.config/lane/power-modes.lua")
end

-- Modos por defecto. Se escriben al disco si el config no existe.
local DEFAULTS = {
  active = "balanceado",
  modes = {
    {
      id          = "ahorro",
      name        = "Ahorro",
      description = "Mínimo consumo. Baja el rendimiento y la frecuencia.",
      governor    = "powersave",
      min_perf_pct = 30,
      max_perf_pct = 50,
      no_turbo    = 1,
      script      = nil,
    },
    {
      id          = "balanceado",
      name        = "Balanceado",
      description = "Uso diario. Deja que el sistema decida.",
      governor    = "schedutil",
      min_perf_pct = 30,
      max_perf_pct = 100,
      no_turbo    = 1,
      script      = nil,
    },
    {
      id          = "rendimiento",
      name        = "Rendimiento",
      description = "Máximo rendimiento, mayor consumo y calor.",
      governor    = "performance",
      min_perf_pct = 100,
      max_perf_pct = 100,
      no_turbo    = 0,
      script      = nil,
    },
  },
}

-- Serializa una tabla Lua como código Lua (sin dependencias raras).
local function serialize(v, indent)
  indent = indent or 0
  local pad = string.rep("  ", indent)
  if type(v) == "table" then
    local keys = {}
    for k in pairs(v) do keys[#keys + 1] = k end
    -- Primero índices numéricos, luego strings (más legible).
    table.sort(keys, function(a, b)
      local ta, tb = type(a), type(b)
      if ta == tb and ta == "number" then return a < b end
      if ta == tb and ta == "string" then return a < b end
      return ta == "number"
    end)
    local parts = { "{" }
    for _, k in ipairs(keys) do
      local val = v[k]
      local key_str
      if type(k) == "string" and k:match("^[%a_][%w_]*$") then
        key_str = k .. " = "
      elseif type(k) == "string" then
        key_str = string.format("[%q] = ", k)
      else
        key_str = ""
      end
      parts[#parts + 1] = string.format("%s  %s%s,",
        pad, key_str, serialize(val, indent + 1))
    end
    parts[#parts + 1] = pad .. "}"
    return table.concat(parts, "\n")
  elseif type(v) == "string" then
    return string.format("%q", v)
  elseif type(v) == "number" or type(v) == "boolean" then
    return tostring(v)
  elseif v == nil then
    return "nil"
  end
  return "nil"
end

-- Lee el config. Si no existe, crea default y lo escribe.
function M.load()
  local path = M.config_path()
  local f = io.open(path, "r")
  if not f then
    -- Crear default.
    os.execute("mkdir -p " .. string.format("%q", HOME .. "/.config/lane"))
    M.save(DEFAULTS)
    log.info("power", "config creado en %s", path)
    return M.load()
  end
  local chunk = loadfile(path)
  f:close()
  if not chunk then
    log.warn("power", "config inválido en %s, usando default", path)
    return DEFAULTS
  end
  local ok, cfg = pcall(chunk)
  if not ok or type(cfg) ~= "table" or not cfg.modes then
    log.warn("power", "config inválido, usando default")
    return DEFAULTS
  end
  return cfg
end

-- Escribe el config.
function M.save(cfg)
  local path = M.config_path()
  os.execute("mkdir -p " .. string.format("%q", HOME .. "/.config/lane"))
  local f = io.open(path, "w")
  if not f then return false, "no se puede escribir " .. path end
  f:write("-- Config de modos de energía de LANE.\n")
  f:write("-- Editado por lane-battery o a mano.\n")
  f:write("return ")
  f:write(serialize(cfg, 0))
  f:write("\n")
  f:close()
  return true
end

-- Lee el estado actual del sistema. Devuelve:
--   { governor, min_perf_pct, max_perf_pct, no_turbo }
function M.detect()
  local function read(p)
    local f = io.open(p, "r")
    if not f then return nil end
    local v = (f:read("*a") or ""):gsub("%s+$", "")
    f:close()
    return v
  end
  local gov = read("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor")
  local minp = tonumber(read("/sys/devices/system/cpu/intel_pstate/min_perf_pct") or "")
  local maxp = tonumber(read("/sys/devices/system/cpu/intel_pstate/max_perf_pct") or "")
  local nt  = tonumber(read("/sys/devices/system/cpu/intel_pstate/no_turbo") or "")
  return {
    governor     = gov,
    min_perf_pct = minp,
    max_perf_pct = maxp,
    no_turbo     = nt,
  }
end

-- Valida la contraseña con sudo -S -v. Devuelve true si quedó
-- activo el timestamp de sudo.
local function sudo_validate(pw)
  if not pw or pw == "" then return false end
  local tmp = "/tmp/lane-power-sudo-rc"
  os.remove(tmp)
  local cmd = string.format(
    "printf %%s\\\\n %s | sudo -S -v >/dev/null 2>&1; echo $? > %s",
    "'" .. pw:gsub("'", "'\\''") .. "'",
    "'" .. tmp .. "'")
  os.execute(cmd)
  local f = io.open(tmp, "r")
  if not f then return false end
  local rc = tonumber((f:read("*a") or ""):match("(%-?%d+)"))
  f:close()
  os.remove(tmp)
  return rc == 0
end

-- Arma el argv del helper a partir de la config del modo.
local function build_helper_args(mode)
  local args = {}
  if mode.governor then
    args[#args + 1] = "--governor"
    args[#args + 1] = "'" .. mode.governor .. "'"
  end
  if mode.min_perf_pct then
    args[#args + 1] = "--min-perf"
    args[#args + 1] = tostring(mode.min_perf_pct)
  end
  if mode.max_perf_pct then
    args[#args + 1] = "--max-perf"
    args[#args + 1] = tostring(mode.max_perf_pct)
  end
  if mode.no_turbo ~= nil then
    args[#args + 1] = "--no-turbo"
    args[#args + 1] = tostring(mode.no_turbo)
  end
  if mode.script and mode.script ~= "" then
    args[#args + 1] = "--script"
    args[#args + 1] = "'" .. mode.script:gsub("'", "'\\''") .. "'"
  end
  return table.concat(args, " ")
end

-- Aplica un modo. Flujo:
--   1. sudo -S -v  (valida password, deja cache por 5 min)
--   2. sudo -n lane-power-apply <args>  (usa el cache, sin pedir)
-- on_done(ok, err) se invoca con el resultado.
function M.apply(cfg, id, pw, on_done)
  local mode
  for _, m in ipairs(cfg.modes or {}) do
    if m.id == id then mode = m; break end
  end
  if not mode then
    if on_done then on_done(false, "modo desconocido: " .. tostring(id)) end
    return
  end
  if not sudo_validate(pw) then
    if on_done then on_done(false, "contraseña incorrecta") end
    return
  end
  local args = build_helper_args(mode)
  local cmd = "sudo -n /usr/local/bin/lane-power-apply " .. args
  log.info("power", "aplicando %s: %s", id, cmd)
  local f = io.popen(cmd .. " 2>&1", "r")
  if not f then
    if on_done then on_done(false, "io.popen falló") end
    return
  end
  local out = f:read("*a") or ""
  local ok, _, code = f:close()
  if code == 0 then
    if on_done then on_done(true, out) end
  else
    if on_done then on_done(false, out ~= "" and out or ("rc=" .. tostring(code))) end
  end
end

-- Aplica sin pedir password (asume que el usuario ya la validó).
function M.apply_cached(cfg, id, on_done)
  local mode
  for _, m in ipairs(cfg.modes or {}) do
    if m.id == id then mode = m; break end
  end
  if not mode then
    if on_done then on_done(false, "modo desconocido") end
    return
  end
  local args = build_helper_args(mode)
  local cmd = "sudo -n /usr/local/bin/lane-power-apply " .. args .. " 2>&1"
  local f = io.popen(cmd, "r")
  if not f then
    if on_done then on_done(false, "io.popen falló") end
    return
  end
  local out = f:read("*a") or ""
  local ok, _, code = f:close()
  if on_done then
    if code == 0 then on_done(true, out)
    else on_done(false, out ~= "" and out or ("rc=" .. tostring(code))) end
  end
end

-- ¿El helper está instalado?
function M.helper_installed()
  local f = io.open("/usr/local/bin/lane-power-apply", "r")
  if f then f:close() return true end
  return false
end

M.DEFAULTS = DEFAULTS
return M
