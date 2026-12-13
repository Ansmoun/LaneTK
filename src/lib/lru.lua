-- lru.lua: cache LRU con presupuesto de entradas y política de desalojo
-- (tarea K1). Antes cada cache del toolkit crecía sin límite y el único
-- remedio era un clear manual que tiraba TODO el cache (pico de coste al
-- reconstruir). Aquí el desalojo es por entrada (la menos usada) con
-- callback opcional para liberar el recurso (unref de Pango, destroy de
-- surface Cairo).
--
-- Uso:
--   local lru = require("lib.lru")
--   local c = lru.new(500, function(k, v) liberar(v) end)
--   c:put("k", v); local v = c:get("k"); c:clear(); c:len()
--
-- Los valores PUEDEN ser false (cache de misses negativos): get distingue
-- nil (no está) de false (está, miss conocido).

local M = {}
M.__index = M

function M.new(max_items, on_evict)
    return setmetatable({
        max = max_items or 1000,
        on_evict = on_evict,
        map = {},      -- key -> { v = valor, prev, next }
        head = nil,    -- más reciente
        tail = nil,    -- menos reciente
        count = 0,
        _stat_evictions = 0,
    }, M)
end

local function unlink(c, n)
    if n.prev then n.prev.next = n.next else c.head = n.next end
    if n.next then n.next.prev = n.prev else c.tail = n.prev end
end

local function push_front(c, n)
    n.prev = nil
    n.next = c.head
    if c.head then c.head.prev = n end
    c.head = n
    if not c.tail then c.tail = n end
end

-- Devuelve valor, encontrado. found=false => no está; true => está
-- (valor puede ser false si se cacheó un miss).
function M.get(c, key)
    local n = c.map[key]
    if not n then return nil, false end
    unlink(c, n)
    push_front(c, n)
    return n.v, true
end

-- Inserta/actualiza. Desaloja por la cola LRU hasta caber en max.
function M.put(c, key, value)
    local n = c.map[key]
    if n then
        n.v = value
        unlink(c, n)
        push_front(c, n)
        return
    end
    while c.count >= c.max do
        local viejo = c.tail
        if not viejo then break end
        unlink(c, viejo)
        c.map[viejo.k] = nil
        c.count = c.count - 1
        c._stat_evictions = c._stat_evictions + 1
        if c.on_evict then c.on_evict(viejo.k, viejo.v) end
    end
    n = { k = key, v = value }
    c.map[key] = n
    push_front(c, n)
    c.count = c.count + 1
end

function M.len(c)
    return c.count
end

function M.clear(c)
    if c.on_evict then
        for k, n in pairs(c.map) do
            c.on_evict(k, n.v)
        end
    end
    c.map = {}
    c.head, c.tail, c.count = nil, nil, 0
end

return M
