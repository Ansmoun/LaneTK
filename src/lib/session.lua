-- session.lua: estado compartido del entorno LANE.
--
-- Reemplaza los archivos ad-hoc (/tmp/lane-dock-geometry,
-- /tmp/lane-launcher-open) por un unico documento JSON con scopes
-- nombrados. Cada satelite publica el suyo; nadie pisa al otro.
--
-- Uso:
--   local session = require("lib.session")
--   local s = session.new(srv, "lane-bar")
--   s:set("dock", { present = true, x = 0, y = 0, w = 1024, h = 28 })
--   local dock = s:get("dock")
--   s:on("dock",    function(d)   ... end)
--   s:watch(        function(st)  ... end)
--   s:close()   -- al salir, desregistra este cliente
--
-- Path: $XDG_RUNTIME_DIR/lane-session.json
--       (fallback /tmp/lane-session-<uid>.json).
--
-- Escritura atomica: tmp + rename, protegida con flock(LOCK_EX)
-- para que dos escritores concurrentes no pierdan updates en el
-- read-modify-write.
--
-- Deteccion de cambios: un timer de 200ms relee el archivo y
-- compara el contador _gen. Coincide con la granularidad de
-- Server:_check_trigger, no añade wakeups extra respecto al
-- comportamiento actual.

local ffi  = require("ffi")
local json = require("lib.helpers.json")
local log  = require("lib.log")

ffi.cdef[[
    int flock(int fd, int operation);
    int close(int fd);
    int getpid(void);
    int open(const char *pathname, int flags, ...);
]]

-- Valores de flags para Linux x86_64.
local LOCK_EX  = 2
local LOCK_UN  = 8
local O_RDWR   = 2
local O_CREAT  = 64      -- 0100 octal
local MODE_600 = 0x180   -- 0600 octal

local M = {}
local Session = {}
Session.__index = Session

-- ─────────────────────────────────────────────────────────────────
-- Paths
-- ─────────────────────────────────────────────────────────────────

local function pick_path()
    local xdg = os.getenv("XDG_RUNTIME_DIR")
    if xdg and xdg ~= "" then
        return xdg .. "/lane-session.json"
    end
    local uid = os.getenv("UID") or "unknown"
    return "/tmp/lane-session-" .. uid .. ".json"
end

local SESSION_PATH = pick_path()
local LOCK_PATH    = SESSION_PATH .. ".lock"

-- ─────────────────────────────────────────────────────────────────
-- I/O helpers
-- ─────────────────────────────────────────────────────────────────

local function read_file(path)
    local f = io.open(path, "r")
    if not f then return nil end
    local data = f:read("*a")
    f:close()
    return data
end

-- Escritura atomica: tmp + rename. rename(2) es atomico dentro del
-- mismo filesystem. Incluimos el pid en el nombre del tmp para que
-- dos procesos con la misma marca de segundo no colisionen aunque
-- el flock fallase.
local function write_atomic(path, data)
    local tmp = path .. ".tmp." .. tostring(ffi.C.getpid())
    local f, err = io.open(tmp, "w")
    if not f then return nil, err end
    f:write(data)
    f:close()
    local ok, rerr = os.rename(tmp, path)
    if not ok then
        os.remove(tmp)
        return nil, rerr or "rename fallo"
    end
    return true
end

-- ─────────────────────────────────────────────────────────────────
-- Locking
-- ─────────────────────────────────────────────────────────────────

local function lock_exclusive()
    local fd = ffi.C.open(LOCK_PATH, O_CREAT + O_RDWR, MODE_600)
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

-- ─────────────────────────────────────────────────────────────────
-- State helpers
-- ─────────────────────────────────────────────────────────────────

local RESERVED = { _v = true, _gen = true, _clients = true }

local function empty_state()
    return { _v = 1, _gen = 0, _clients = {} }
end

local function load_state()
    local data = read_file(SESSION_PATH)
    if not data or data == "" then return empty_state() end
    local v, err = json.decode(data)
    if type(v) ~= "table" then
        log.warn("session", "estado corrupto (%s), reiniciando",
            tostring(err))
        return empty_state()
    end
    v._v       = v._v or 1
    v._gen     = v._gen or 0
    v._clients = v._clients or {}
    return v
end

-- Incrementa _gen y persiste. Asume que el llamador sostiene el lock.
local function write_state(state)
    state._gen = (state._gen or 0) + 1
    local s, err = json.encode(state)
    if not s then
        log.error("session", "json.encode fallo: %s", tostring(err))
        return nil
    end
    local ok, werr = write_atomic(SESSION_PATH, s)
    if not ok then
        log.error("session", "write fallo: %s", tostring(werr))
        return nil
    end
    return state._gen
end

-- ─────────────────────────────────────────────────────────────────
-- API publica
-- ─────────────────────────────────────────────────────────────────

function M.new(srv, client_name)
    client_name = client_name
        or ("pid-" .. tostring(ffi.C.getpid()))

    local self = setmetatable({}, Session)
    self.srv        = srv
    self.name       = client_name
    self.scope_cbs  = {}    -- scope -> { cb, ... }
    self.watch_cbs  = {}    -- { cb, ... }
    self.last_gen   = nil   -- generacion vista por ultima vez
    self.poll_timer = nil

    -- Registro del cliente. Una sola escritura inicial; el lock
    -- garantiza que no chocamos con otro cliente que este haciendo
    -- su propio registro en el mismo instante.
    local lfd   = lock_exclusive()
    local state = load_state()
    state._clients[client_name] = {
        pid = tonumber(ffi.C.getpid()),
        ts  = os.time(),
    }
    self.last_gen = write_state(state)
    unlock(lfd)

    if srv then self:_start_poll() end
    return self
end

function Session:_start_poll()
    local me = self
    self.poll_timer = self.srv:add_timer(200, function()
        me:_poll()
    end)
end

-- Relee el archivo y dispara callbacks si _gen cambio.
function Session:_poll()
    local data = read_file(SESSION_PATH)
    if not data then return end
    local state = json.decode(data)
    if type(state) ~= "table" then return end
    local gen = state._gen or 0
    if gen == self.last_gen then return end
    self.last_gen = gen

    -- No llevamos diff por scope; disparamos todos los callbacks
    -- registrados. Los scopes son pocos (2-4) y los callbacks ya
    -- deben ser idempotentes. En Fase 2, si hiciera falta precision,
    -- guardamos copia del scope previo por cliente.
    for scope, cbs in pairs(self.scope_cbs) do
        local value = state[scope]
        for _, cb in ipairs(cbs) do
            local ok, e = pcall(cb, value, state)
            if not ok then
                log.warn("session", "cb %s fallo: %s",
                    tostring(scope), tostring(e))
            end
        end
    end
    for _, cb in ipairs(self.watch_cbs) do
        local ok, e = pcall(cb, state)
        if not ok then
            log.warn("session", "watch cb fallo: %s", tostring(e))
        end
    end
end

-- Lectura puntual de un scope. No dispara callbacks ni actualiza
-- last_gen (es una lectura, no una deteccion de cambio).
function Session:get(scope)
    local data = read_file(SESSION_PATH)
    if not data then return nil end
    local state = json.decode(data)
    if type(state) ~= "table" then return nil end
    return state[scope]
end

-- Snapshot completo (incluye _clients, _v, _gen).
function Session:snapshot()
    return load_state()
end

-- Merge (o replace) del scope. Devuelve el scope resultante o nil.
--   s:set("dock", { x = 100 })         -- merge: solo cambia x
--   s:set("dock", { x = 0, y = 0 }, true)  -- replace total
function Session:set(scope, value, replace)
    if RESERVED[scope] then
        log.warn("session", "scope reservado: %s", tostring(scope))
        return nil
    end
    if type(value) ~= "table" then
        log.warn("session", "valor no-tabla para scope %s",
            tostring(scope))
        return nil
    end
    local lfd   = lock_exclusive()
    local state = load_state()
    if replace then
        state[scope] = value
    else
        local cur = state[scope]
        if type(cur) == "table" then
            for k, v in pairs(value) do cur[k] = v end
        else
            state[scope] = value
        end
    end
    local new_scope = state[scope]
    local gen = write_state(state)
    unlock(lfd)
    if gen then self.last_gen = gen end
    return new_scope
end

-- Borra el scope (deja de existir para los demas).
function Session:clear(scope)
    local lfd   = lock_exclusive()
    local state = load_state()
    state[scope] = nil
    local gen = write_state(state)
    unlock(lfd)
    if gen then self.last_gen = gen end
    return gen ~= nil
end

-- Registra callback para un scope. Se dispara en _poll cuando _gen
-- cambia, con (scope_value, full_state).
function Session:on(scope, cb)
    if type(cb) ~= "function" then return end
    self.scope_cbs[scope] = self.scope_cbs[scope] or {}
    table.insert(self.scope_cbs[scope], cb)
end

-- Callback global: se dispara con (full_state) ante cualquier cambio.
function Session:watch(cb)
    if type(cb) ~= "function" then return end
    table.insert(self.watch_cbs, cb)
end

-- Desregistra callbacks. Con scope, solo borra los de ese scope.
-- Sin scope, borra todos (scope y global).
function Session:unwatch(scope)
    if not scope then
        self.scope_cbs = {}
        self.watch_cbs = {}
        return
    end
    if self.scope_cbs then self.scope_cbs[scope] = nil end
end

-- Desregistra el cliente. Llamar al salir del daemon.
function Session:close()
    if self.poll_timer then
        self.poll_timer:cancel()
        self.poll_timer = nil
    end
    local lfd   = lock_exclusive()
    local state = load_state()
    state._clients[self.name] = nil
    write_state(state)
    unlock(lfd)
end

function M.path()
    return SESSION_PATH
end

return M
