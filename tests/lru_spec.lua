-- spec de regresion del modulo LRU (tarea K1): desalojo por recencia,
-- on_evict con (clave, valor), actualizacion mueve al frente, valores
-- false (misses) distinguibles de ausentes, clear libera todo.
local lru = require("lib.lru")
local evictos = {}

local c = lru.new(3, function(k, v) evictos[#evictos+1] = k .. "=" .. tostring(v) end)

-- get de clave ausente
local v, found = c:get("x")
assert(v == nil and found == false, "get ausente debe dar nil,false")

-- put 3: caben
c:put("a", 1); c:put("b", 2); c:put("c", 3)
assert(c:len() == 3, "len tras 3 puts")

-- tocar 'a' la hace mas reciente que 'b': el desalojo de 'd' saca 'b'
assert(c:get("a") == 1)
c:put("d", 4)
assert(c:len() == 3, "len tras desalojo")
assert(c:get("b") == nil, "'b' (menos reciente) debia ser desalojada")
assert(c:get("a") == 1 and c:get("d") == 4 and c:get("c") == 3, "las otras siguen")
assert(#evictos == 1 and evictos[1] == "b=2", "on_evict recibio la entrada desalojada")

-- update de clave existente no crece ni desaloja
c:put("d", 44)
assert(c:len() == 3 and c:get("d") == 44)

-- valores false: cache de miss negativo
c:put("miss", false)
local f2, ok2 = c:get("miss")
assert(f2 == false and ok2 == true, "false cacheado debe ser false,true")

-- clear libera todo vía on_evict
evictos = {}
c:clear()
assert(c:len() == 0)
assert(#evictos == 3, "clear debe pasar todas por on_evict")

-- desalojo en ráfaga: nunca supera max
local c2 = lru.new(10)
for i = 1, 1000 do c2:put("k" .. i, i) end
assert(c2:len() == 10, "rafaga de 1000 en cache de 10")
assert(c2:get("k999") == 999 and c2:get("k1000") == 1000)
assert(c2:get("k1") == nil)

print("OK: lru_spec (recencia, on_evict, false, clear, ráfaga)")
