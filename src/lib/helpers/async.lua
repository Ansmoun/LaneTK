-- async_shell: ejecuta un comando shell en background sin bloquear
-- el event loop. Cuando termina, llama a un callback con el codigo
-- de salida y el stdout.
--
-- Es el equivalente de awful.spawn.easy_async_with_shell.
--
-- Uso:
--   local A = require("lib.helpers.async")
--   A.async_shell(srv, "ls -la /tmp", function(code, out)
--       print(code, out)
--   end)

local M = {}

local counter = 0

-- Lanza el comando en background. Devuelve un handle con :cancel().
function M.async_shell(srv, cmd, cb)
    counter = counter + 1
    local tag = tostring(os.time()) .. "-" .. tostring(counter)
    local base = "/tmp/lanetk-async-" .. tag
    local sh_file   = base .. ".sh"
    local out_file  = base .. ".out"
    local err_file  = base .. ".err"
    local done_file = base .. ".done"

    -- Escribir el script
    local f = io.open(sh_file, "w")
    if not f then
        cb(-1, "", "no se pudo escribir " .. sh_file)
        return
    end
    f:write("#!/bin/sh\n")
    -- ( ... ) envuelve el cmd en un subshell para que la
    -- redirección aplique a TODO el bloque. Sin esto, con un
    -- cmd multi-línea (script con heredoc o varios comandos
    -- separados por ;), el "> out 2> err" se aplica solo al
    -- último comando y el resto de la salida se pierde.
    f:write("(\n")
    f:write(cmd .. "\n")
    f:write(") > " .. out_file .. " 2> " .. err_file .. "\n")
    f:write("echo $? > " .. done_file .. "\n")
    f:write("rm -f " .. sh_file .. "\n")
    f:close()

    -- Ejecutar en background
    os.execute("chmod +x " .. sh_file .. " 2>/dev/null; " ..
               sh_file .. " >/dev/null 2>&1 &")

    -- Poller: cada 150ms comprueba si existe .done.
    -- add_timer (periodico) es lo correcto aqui: queremos
    -- reintentar indefinidamente hasta que aparezca el archivo.
    -- NO migrar a add_timeout, que solo dispararia una vez.
    local h = {}
    h.timer = srv:add_timer(150, function()
        local df = io.open(done_file, "r")
        if not df then return end
        local code = tonumber(df:read("*l")) or 0
        df:close()

        local of = io.open(out_file, "r")
        local out = of and of:read("*a") or ""
        if of then of:close() end

        local ef = io.open(err_file, "r")
        local err = ef and ef:read("*a") or ""
        if ef then ef:close() end

        os.remove(out_file)
        os.remove(err_file)
        os.remove(done_file)

        if h.timer then h.timer:cancel(); h.timer = nil end

        local ok, e = pcall(cb, code, out, err)
        if not ok then
            io.stderr:write("async_shell callback error: " .. tostring(e) .. "\n")
        end
    end)

    h.cancel = function()
        if h.timer then h.timer:cancel(); h.timer = nil end
        os.remove(sh_file)
        os.remove(out_file)
        os.remove(err_file)
        os.remove(done_file)
    end

    return h
end

-- async_run: variante de async_shell con timeout y firma
-- cb(ok, out, err), donde ok es boolean.
--
-- Uso:
--   A.async_run(srv, "nmcli ...", 5, function(ok, out, err) ... end)
--
-- El timeout es real: si el comando no termina en timeout_s
-- segundos, se cancela el handle y se invoca cb(false, "", "timeout").
-- code == -1 en async_shell (spawn fail) se traduce a
-- cb(false, "", "spawn fail" o el err que devolvio el spawn).
--
-- Ver tambien async_run_key para serializacion por clave.
function M.async_run(srv, cmd, timeout_s, cb)
    timeout_s = timeout_s or 10
    local finished = false
    local tmr

    local function fire(ok, out, err)
        if finished then return end
        finished = true
        if tmr then tmr:cancel(); tmr = nil end
        local p, e = pcall(cb, ok, out or "", err or "")
        if not p then
            io.stderr:write("async_run cb error: " .. tostring(e) .. "\n")
        end
    end

    local h = M.async_shell(srv, cmd, function(code, out, err)
        if finished then return end
        if code == -1 then
            fire(false, "", (err ~= "" and err) or "spawn fail")
        else
            fire(code == 0, out, err)
        end
    end)

    tmr = srv:add_timeout(timeout_s * 1000, function()
        tmr = nil
        if finished then return end
        if h and h.cancel then h.cancel() end
        fire(false, "", "timeout")
    end)

    return h
end

local _inflight = {}

-- async_run_key: como async_run pero serializa por key. Si ya hay
-- un comando en vuelo con esa key, se invoca cb(false, "", "busy")
-- en vez de lanzar otro. Util para no disparar 3 nmcli en paralelo
-- cuando dos tabs piden lo mismo en el mismo tick.
function M.async_run_key(srv, key, cmd, timeout_s, cb)
    if _inflight[key] then
        cb(false, "", "busy")
        return nil
    end
    _inflight[key] = true
    local h = M.async_run(srv, cmd, timeout_s, function(ok, out, err)
        _inflight[key] = nil
        cb(ok, out, err)
    end)
    -- Si cb se disparo sincronicamente (p.ej. spawn fail),
    -- _inflight[key] ya esta en nil y no hay que sobreescribirlo
    -- con un handle muerto.
    if _inflight[key] then
        _inflight[key] = h
    end
    return h
end

return M
