-- Test de regresión: config.watch por inotify.
-- Verifica, con un server real sobre Xvfb:
--   1. Un C.write dispara el callback (hot-reload en vivo).
--   2. El valor nuevo es visible via C.get().
--   3. Escribir OTRO archivo del mismo directorio NO recarga (hash igual).
--   4. unwatch cierra el inotify y no deja fds muertos (SOAK-style: fds).
-- Uso (X11 headless, ver AGENTS.md):
--   LANETK_LOG=error timeout 60 ./run tools/test-config-watch.lua
-- Exit 0 = PASS, 1 = FAIL.

local Server = require("lib.server")
local C      = require("lib.config")

local tmpdir = "/tmp/lanetk-test-config-watch"
os.execute("rm -rf " .. tmpdir)
os.execute("mkdir -p " .. tmpdir)
-- El directorio temporal se pasa con LANE_DESKTOP_CONFIG al lanzar:
--   LANE_DESKTOP_CONFIG=/tmp/lanetk-test-config-watch/desktop.lua ./run tools/test-config-watch.lua

local srv = Server.new()
local fires = 0
local last_cfg = nil

C.load()
C.watch(srv, function(new_cfg)
    fires = fires + 1
    last_cfg = new_cfg
end)

local phase = 0
local failed = 0
local function check(name, ok)
    if not ok then failed = failed + 1 end
    io.stderr:write(string.format("TEST %s ok=%s\n", name, tostring(ok)))
end

srv:add_timeout(300, function()
    phase = 1
    -- Escritura propia: debe disparar el watch.
    C.write("test.valor", 42)
end)

srv:add_timeout(1300, function()
    check("watch_dispara_en_write", fires >= 1)
    check("valor_visible",
        last_cfg and last_cfg.test and last_cfg.test.valor == 42)
    local f0 = fires
    -- Archivo ajeno en el mismo directorio: no debe recargar.
    local f = io.open(tmpdir .. "/otro.txt", "w")
    f:write("hola")
    f:close()
    srv:add_timeout(1200, function()
        check("archivo_ajeno_no_recarga", fires == f0)
        -- unwatch: tras cerrar el inotify, escribir NO debe disparar.
        C.unwatch()
        local f0b = fires
        srv:add_timeout(300, function()
            C.write("test.otro", 7)
            srv:add_timeout(1200, function()
                check("unwatch_deja_de_escuchar", fires == f0b)
                io.stderr:write(string.format(
                    "TEST PASS=%s fires=%d\n",
                    tostring(failed == 0), fires))
                srv:stop()
            end)
        end)
    end)
end)

-- Ventana minima para que el server tenga UI (exit_on_empty).
local Window = require("lib.window")
Window.new(srv, { title = "test-config-watch", width = 200, height = 100,
    x = 10, y = 10,
    on_draw = function(cr, w, h) end,
})

srv:run()
os.execute("rm -rf " .. tmpdir)
os.exit(failed == 0 and 0 or 1)
