-- config.lua: política de topología del entorno LANE.
--
-- Separado de data/config.lua (que gestiona conf.lua: apariencia,
-- animaciones, paletas). Este módulo gestiona desktop.lua: qué corre,
-- dónde y cómo se acoplan barra, launcher y otros satélites.
--
-- Uso típico:
--   local C = require("lib.config")
--   local cfg = C.load()                    -- tabla con defaults aplicados
--   C.write("bar.enabled", false)           -- dot-path
--   C.write({ launcher = { anchor = "free" } })  -- merge de tabla
--   C.watch(function(new_cfg) ... end)      -- cambios externos
--
-- Cadena de fallback de load():
--   1. $LANE_DESKTOP_CONFIG        (override de debug)
--   2. ~/.config/lane/desktop.lua  (generado por la app de config)
--   3. /opt/lane/config/desktop.default.lua  (system default)
--   4. DEFAULTS empotrados abajo    (último recurso)
--
-- Si (1)-(3) no existen, load() devuelve DEFAULTS. Es decir: sin
-- desktop.lua en disco, el comportamiento es idéntico a antes de
-- introducir este módulo. Cero regresión.

local ffi  = require("ffi")
local log  = require("lib.log")

ffi.cdef[[
    int flock(int fd, int operation);
    int close(int fd);
    int getpid(void);
    int open(const char *pathname, int flags, ...);
]]

local LOCK_EX  = 2
local LOCK_UN  = 8
local O_RDWR   = 2
local O_CREAT  = 64
local MODE_600 = 0x180

local M = {}

-- ─────────────────────────────────────────────────────────────────
-- DEFAULTS: sin archivo en disco, esto es lo que rige.
-- Reproduce exactamente el comportamiento previo a este módulo.
-- ─────────────────────────────────────────────────────────────────

M.DEFAULTS = {
    bar = {
        enabled       = true,
        monitor       = nil,        -- nil = lo que diga el tema. cursor|primary|focused|<name>
        follow_cursor = nil,        -- nil = lo que diga el tema
        visibility    = "smart",    -- always|smart|hidden
        theme         = "dock",     -- dock|kde|win10|...
        -- Overrides de geometría. nil = usar el default del tema.
        position      = nil,        -- top|bottom|left|right
        height        = nil,        -- <px>
        margin        = nil,        -- {top, right, bottom, left}
        -- position, height, width, style los define el estilo
        -- seleccionado en layout.lua, no acá. No los exponemos
        -- en config hasta que haga falta override explícito.
    },
    launcher = {
        anchor        = "dock",     -- dock|monitor-center|monitor-top|monitor-{top,bottom}-{left,right}|cursor|start|free
        gap           = 8,          -- separación del dock (anchor=dock)
        margin        = 12,         -- margen desde el borde (anchors monitor-*)
        follow_dock   = true,
        theme         = "sidebar",   -- sidebar|minimal|...
        size          = { w = 640, h = 460 },
        sections = {
            enabled   = false,      -- Fase 3
            builtin   = true,       -- Recientes + Todas siempre visibles
        },
    },
    -- Secciones compartidas del entorno (tarea L2): UN solo formato en
    -- ~/.config/lane/ para núcleo, módulos y apps. Una sección solo se
    -- llena de claves cuando hay un consumidor real migrado.
    theme = {
        palette       = nil,        -- nombre de paleta en palettes/ (nil = default)
    },
    keys = {
        -- atajos globales de sesión; vacío = los del WM/sxhkd
    },
    apps = {
        terminal      = "laneter",  -- terminal del entorno
        browser       = nil,        -- nil = xdg-open
    },
    session = {
        wm            = nil,        -- nil = cadena de reserva de lane-session
        logout_cmd    = nil,        -- nil = apps/logout.lua
    },
    screenshot = {
        dir           = nil,        -- nil = ~/Imágenes/lane
        format        = "png",      -- png|jpg
        delay_ms      = 0,          -- retardo antes de capturar
        rec = {                     -- grabación de video (ffmpeg)
            quality   = "mid",      -- low|mid|high|custom
            preset    = "veryfast",
            crf       = 23,
        },
    },
}

-- ─────────────────────────────────────────────────────────────────
-- Validación de schema (tarea L2): tipos esperados por dot-path.
-- Un valor de tipo distinto se descarta con warning y cae al default:
-- la config nunca rompe el arranque por un typo del usuario.
-- ─────────────────────────────────────────────────────────────────
-- ─────────────────────────────────────────────────────────────────
-- Paths
-- ─────────────────────────────────────────────────────────────────

local function user_path()
    return (os.getenv("HOME") or ".") .. "/.config/lane/desktop.lua"
end

local function system_path()
    return "/opt/lane/config/desktop.default.lua"
end

local function env_path()
    local p = os.getenv("LANE_DESKTOP_CONFIG")
    if p and p ~= "" then return p end
    return nil
end

-- ─────────────────────────────────────────────────────────────────
-- Utilidades
-- ─────────────────────────────────────────────────────────────────

local function read_file(path)
    if not path then return nil end
    local f = io.open(path, "r")
    if not f then return nil end
    local data = f:read("*a")
    f:close()
    return data
end

-- Hash djb2 rápido para detección de cambios sin stat().
local function hash_str(s)
    if not s then return nil end
    local h = 5381
    for i = 1, #s do
        h = (h * 33 + s:byte(i)) % 4294967296
    end
    return h
end

-- Merge profundo: b sobre a. No muta a.
local function deep_merge(a, b)
    if type(a) ~= "table" or type(b) ~= "table" then return b end
    local out = {}
    for k, v in pairs(a) do out[k] = v end
    for k, v in pairs(b) do
        if type(v) == "table" and type(out[k]) == "table" then
            out[k] = deep_merge(out[k], v)
        else
            out[k] = v
        end
    end
    return out
end

-- Copia profunda.
local function deep_copy(t)
    if type(t) ~= "table" then return t end
    local out = {}
    for k, v in pairs(t) do out[k] = deep_copy(v) end
    return out
end

-- Navega un dot-path ("bar.enabled") sobre una tabla.
local function get_path(t, path)
    local cur = t
    for part in path:gmatch("[^.]+") do
        if type(cur) ~= "table" then return nil end
        cur = cur[part]
    end
    return cur
end

-- Asigna un dot-path sobre una tabla. Crea tablas intermedias.
local function set_path(t, path, value)
    local parts = {}
    for part in path:gmatch("[^.]+") do parts[#parts + 1] = part end
    if #parts == 0 then return end
    local cur = t
    for i = 1, #parts - 1 do
        if type(cur[parts[i]]) ~= "table" then cur[parts[i]] = {} end
        cur = cur[parts[i]]
    end
    cur[parts[#parts]] = value
end

local SCHEMA = {
    ["bar.enabled"]       = "boolean",
    ["bar.monitor"]       = "string?",
    ["bar.follow_cursor"] = "boolean?",
    ["bar.visibility"]    = "string",
    ["bar.theme"]         = "string",
    ["bar.position"]      = "string?",
    ["bar.height"]        = "number?",
    ["launcher.anchor"]   = "string",
    ["launcher.gap"]      = "number",
    ["launcher.margin"]  = "number",
    ["launcher.follow_dock"] = "boolean",
    ["launcher.theme"]    = "string",
    ["launcher.size"]     = "table",
    ["launcher.sections.enabled"] = "boolean",
    ["launcher.sections.builtin"] = "boolean",
    ["theme.palette"]     = "string?",
    ["apps.terminal"]     = "string",
    ["apps.browser"]      = "string?",
    ["session.wm"]        = "string?",
    ["session.logout_cmd"] = "string?",
    ["screenshot.dir"]    = "string?",
    ["screenshot.format"] = "string",
    ["screenshot.delay_ms"] = "number",
    ["screenshot.rec.quality"] = "string",
    ["screenshot.rec.preset"]  = "string",
    ["screenshot.rec.crf"]     = "number",
}

local function tipo_ok(valor, esperado)
    local nil_ok = esperado:sub(-1) == "?"
    if nil_ok then esperado = esperado:sub(1, -2) end
    if valor == nil then return nil_ok end
    return type(valor) == esperado
end

-- Devuelve la config con los valores fuera de schema reemplazados por
-- el default correspondiente (y un warning por cada uno).
local function validar(effective)
    for path, esperado in pairs(SCHEMA) do
        local v = get_path(effective, path)
        if not tipo_ok(v, esperado) then
            log.warn("config", "%s = %s no es %s: uso el default",
                     path, tostring(v), esperado)
            set_path(effective, path, get_path(M.DEFAULTS, path))
        end
    end
    return effective
end


-- ─────────────────────────────────────────────────────────────────
-- Load
-- ─────────────────────────────────────────────────────────────────

local _cache = nil
local _cache_source = nil  -- path del que se cargó
local _cache_hash = nil

-- Carga un archivo .lua que devuelve una tabla. Sigue require-style:
-- dofile con pcall para capturar errores de sintaxis / ejecución.
local function load_lua_table(path)
    if not path then return nil end
    local f = io.open(path, "r")
    if not f then return nil end
    f:close()
    local chunk, err = loadfile(path)
    if not chunk then
        log.warn("config", "loadfile fallo en %s: %s", path, tostring(err))
        return nil
    end
    local ok, result = pcall(chunk)
    if not ok then
        log.warn("config", "ejecucion fallo en %s: %s", path, tostring(result))
        return nil
    end
    if type(result) ~= "table" then
        log.warn("config", "%s no devolvio tabla", path)
        return nil
    end
    return result
end

-- Devuelve la config efectiva (DEFAULTS + user + system, en ese
-- orden de precedencia). Cachea hasta que algo cambie.
function M.load()
    local candidates = { env_path(), user_path(), system_path() }
    local effective = deep_copy(M.DEFAULTS)
    local source = nil
    -- Se aplican de MENOR a MAYOR precedencia para que el último
    -- (user o env) sobreescriba.
    for i = #candidates, 1, -1 do
        local p = candidates[i]
        if p then
            local t = load_lua_table(p)
            if t then
                effective = deep_merge(effective, t)
                source = p
                log.info("config", "capas cargadas: %s", p)
            end
        end
    end
    _cache = validar(effective)
    _cache_source = source
    _cache_hash = hash_str(source and read_file(source) or nil)
    return _cache
end

-- Fuerza recarga ignorando caché.
function M.reload()
    _cache = nil
    return M.load()
end

-- Devuelve la config cacheada, o la carga si aún no está.
function M.get()
    if not _cache then M.load() end
    return _cache
end

-- ─────────────────────────────────────────────────────────────────
-- Serialización
-- ─────────────────────────────────────────────────────────────────

-- Serializa una tabla Lua a texto Lua legible. Orden de claves
-- alfabético para output estable (diff amigable, hash estable).
local function sorted_keys(t)
    local ks = {}
    for k in pairs(t) do ks[#ks + 1] = k end
    table.sort(ks, function(a, b)
        return tostring(a) < tostring(b)
    end)
    return ks
end

local function escape_lua_string(s)
    return (s:gsub('\\', '\\\\'):gsub('"', '\\"'):gsub('\n', '\\n'))
end

local serialize_value

local function serialize_table(t, indent)
    local pad = string.rep("    ", indent)
    local pad_inner = string.rep("    ", indent + 1)
    local out = { "{\n" }
    for _, k in ipairs(sorted_keys(t)) do
        local v = t[k]
        out[#out + 1] = pad_inner
        if type(k) == "string" and k:match("^[%a_][%w_]*$") then
            out[#out + 1] = k
        else
            out[#out + 1] = "[" .. serialize_value(k, indent + 1) .. "]"
        end
        out[#out + 1] = " = "
        out[#out + 1] = serialize_value(v, indent + 1)
        out[#out + 1] = ",\n"
    end
    out[#out + 1] = pad
    out[#out + 1] = "}"
    return table.concat(out)
end

serialize_value = function(v, indent)
    local tv = type(v)
    if tv == "string" then
        return '"' .. escape_lua_string(v) .. '"'
    elseif tv == "number" then
        if v == math.floor(v) then return tostring(math.floor(v)) end
        return tostring(v)
    elseif tv == "boolean" then
        return v and "true" or "false"
    elseif tv == "nil" then
        return "nil"
    elseif tv == "table" then
        return serialize_table(v, indent)
    else
        error("config: no serializable: " .. tv)
    end
end

local HEADER = [[
-- desktop.lua: política de topología del entorno LANE.
--
-- Generado automáticamente por la app de Configuración.
-- Editar a mano es posible, pero los comentarios se perderán en el
-- próximo cambio guardado desde la app.
--
-- Si querés preservar comentarios, copiá este archivo a otra ruta
-- y apuntá la variable de entorno LANE_DESKTOP_CONFIG hacia ella.

return
]]

local function serialize_config(t)
    return HEADER .. serialize_value(t, 0) .. "\n"
end

-- ─────────────────────────────────────────────────────────────────
-- Locking + escritura atómica
-- ─────────────────────────────────────────────────────────────────

local function lock_path_for(p)
    return p .. ".lock"
end

local function lock_exclusive(p)
    local fd = ffi.C.open(lock_path_for(p), O_CREAT + O_RDWR, MODE_600)
    if fd < 0 then return nil end
    if ffi.C.flock(fd, LOCK_EX) ~= 0 then
        ffi.C.close(fd)
        return nil
    end
    return fd
end

local function unlock(fd)
    if not fd then return end
    ffi.C.flock(fd, LOCK_UN)
    ffi.C.close(fd)
end

local function mkdir_parent(p)
    local dir = p:match("^(.+)/[^/]+$")
    if dir then os.execute("mkdir -p '" .. dir .. "'") end
end

local function write_atomic(p, data)
    mkdir_parent(p)
    local tmp = p .. ".tmp." .. tostring(ffi.C.getpid())
    local f, err = io.open(tmp, "w")
    if not f then return nil, err end
    f:write(data)
    f:close()
    local ok, rerr = os.rename(tmp, p)
    if not ok then
        os.remove(tmp)
        return nil, rerr or "rename fallo"
    end
    return true
end

-- ─────────────────────────────────────────────────────────────────
-- API de escritura
-- ─────────────────────────────────────────────────────────────────

-- Escribe un cambio. Dos formas:
--   M.write("bar.enabled", false)             -- dot-path
--   M.write({ bar = { enabled = false } })    -- merge de tabla
--
-- Ambas hacen merge profundo contra la config actual del usuario.
-- Nunca pisan campos no mencionados. Si el archivo del usuario no
-- existe, se crea con la config efectiva actual + el cambio.
function M.write(key_or_table, value)
    local p = env_path() or user_path()

    local lfd = lock_exclusive(p)
    -- Cargar base: user file existente, o DEFAULTS como punto de
    -- partida. Nunca partimos de la config efectiva (que incluiría
    -- overrides del sistema). El archivo del usuario solo contiene
    -- sus propias decisiones; el merge con el system default se
    -- hace en load().
    local base = load_lua_table(p) or deep_copy(M.DEFAULTS)

    if type(key_or_table) == "string" then
        set_path(base, key_or_table, value)
    elseif type(key_or_table) == "table" then
        base = deep_merge(base, key_or_table)
    else
        unlock(lfd)
        return nil, "tipo de clave invalido: " .. type(key_or_table)
    end

    local text = serialize_config(base)
    local ok, err = write_atomic(p, text)
    unlock(lfd)
    if not ok then
        log.error("config", "write fallo: %s", tostring(err))
        return nil, err
    end
    -- Invalidar caché para que el próximo M.get() recargue.
    _cache = nil
    _cache_source = nil
    _cache_hash = nil
    log.info("config", "escrito: %s", p)
    return true
end

-- ─────────────────────────────────────────────────────────────────
-- Watch: detecta cambios externos del archivo del usuario
-- ─────────────────────────────────────────────────────────────────

local _watch_handle = nil
local _watch_timer = nil
local _watch_cbs = {}

-- Dispara los callbacks si el contenido del archivo cambio. El hash
-- hace de dedupe: varios eventos inotify por un mismo guardado
-- (rename + close) solo provocan una recarga.
local function _watch_changed()
    local p = env_path() or user_path()
    local data = read_file(p)
    local h = hash_str(data)
    if h == _cache_hash then return end
    _cache_hash = h
    local new_cfg = M.reload()
    for _, c in ipairs(_watch_cbs) do
        local ok, err = pcall(c, new_cfg)
        if not ok then
            log.warn("config", "watch cb fallo: %s", tostring(err))
        end
    end
end

-- Registra un callback. Se dispara cuando el contenido del archivo
-- del usuario cambia (por la app de config, editor externo, etc.).
-- Debe llamarse DESPUÉS de srv exista. No dispara en el registro
-- inicial, solo ante cambios.
--
-- Hot-reload por inotify: se vigila el DIRECTORIO (no el archivo)
-- porque write_atomic hace rename, que reemplaza el inode: un watch
-- del archivo quedaría sordo tras la primera escritura. Se filtra
-- por nombre de archivo. Si inotify no está disponible, fallback al
-- sondeo de 200 ms de siempre.
function M.watch(srv, cb)
    if type(cb) ~= "function" then return end
    _watch_cbs[#_watch_cbs + 1] = cb
    if _watch_handle or _watch_timer then return end

    local p = env_path() or user_path()
    local dir = p:match("^(.*)/[^/]+$") or "."
    local base = p:match("([^/]+)$")

    local ok, INotify = pcall(require, "lib.inotify")
    local handle
    if ok and INotify then
        local bit = require("bit")
        handle = INotify.watch {
            srv = srv,
            path = dir,
            mask = bit.bor(INotify.MASK.CLOSE_WRITE, INotify.MASK.MOVED_TO,
                           INotify.MASK.CREATE, INotify.MASK.MODIFY),
            callback = function(name)
                -- name nil = evento sin nombre sobre el directorio;
                -- conservador: comprobar hash (barato, dedupe).
                if name == nil or name == base then
                    _watch_changed()
                end
            end,
        }
    end

    if handle then
        _watch_handle = handle
        log.info("config", "watch por inotify en %s (archivo %s)", dir, base)
    else
        _watch_timer = srv:add_timer(200, _watch_changed)
        log.warn("config", "inotify no disponible; watch por sondeo 200ms")
    end
end

function M.unwatch()
    if _watch_handle then
        _watch_handle:close()
        _watch_handle = nil
    end
    if _watch_timer then
        _watch_timer:cancel()
        _watch_timer = nil
    end
    _watch_cbs = {}
end

-- Expone los paths por si la app de config los necesita.
function M.user_path()   return env_path() or user_path() end
function M.system_path() return system_path() end

return M
