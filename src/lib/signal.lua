-- signal.lua: watch de señales POSIX via signalfd.
--
-- Uso:
--   local signal = require("lib.signal")
--   signal.watch(srv, signal.SIGUSR2, function()
--       -- toggle, reload, lo que sea
--   end)
--
-- Cada signal.watch crea un signalfd propio. Linux permite
-- múltiples signalfds; cada uno con su set. Se bloquea la señal
-- con sigprocmask para que el kernel NO la entregue a un handler
-- (LuaJIT no puede reentrar desde un signal handler: PANIC).
--
-- reload.lua usa SIGUSR1 con su propio signalfd. Este módulo
-- existe para que las apps no tengan que duplicar ese boilerplate
-- si quieren reaccionar a otras señales (SIGUSR2 = toggle desde
-- lane-events).
--
-- Los signalfds NO se cierran al hacer stop() del server. El
-- proceso entero termina cuando X se cae.

local ffi = require("ffi")
local log = require("lib.log")

local M = {}

M.SIGUSR1 = 10
M.SIGUSR2 = 12
M.SIGHUP  = 1
M.SIGTERM = 15

M.SIG_BLOCK = 0

-- signalfd_siginfo: 128 bytes, solo necesitamos leer y descartar.
local SIZEOF_SFD_SIGINFO = 128

function M.watch(srv, signum, cb)
    -- sigset_t ya está cdefeado por reload.lua (bindings.cdef.pango
    -- u otro). No redeclaramos para evitar conflictos de tipo.
    local set = ffi.new("sigset_t")
    ffi.C.sigemptyset(set)
    ffi.C.sigaddset(set, signum)

    if ffi.C.sigprocmask(M.SIG_BLOCK, set, nil) ~= 0 then
        log.error("signal", "sigprocmask fallo (signum=%d)", signum)
        return nil
    end

    -- SFD_NONBLOCK = 0x800, SFD_CLOEXEC = 0x80000
    local fd = ffi.C.signalfd(-1, set, 0x800 + 0x80000)
    if fd < 0 then
        log.error("signal", "signalfd fallo (signum=%d)", signum)
        return nil
    end

    log.info("signal", "signalfd creado (signum=%d, fd=%d)", signum, fd)

    srv:add_fd(fd, function()
        local buf = ffi.new("uint8_t[?]", SIZEOF_SFD_SIGINFO)
        while ffi.C.read(fd, buf, SIZEOF_SFD_SIGINFO) > 0 do
            -- drenar
        end
        local ok, err = pcall(cb)
        if not ok then
            log.warn("signal", "callback fallo (signum=%d): %s",
                signum, tostring(err))
        end
    end)

    return fd
end

-- Envía `signum` al proceso `pid`.
function M.send(pid, signum)
    pid = tonumber(pid)
    if not pid or pid < 1 then return false end
    return ffi.C.kill(pid, signum) == 0
end

function M.self_pid()
    return tonumber(ffi.C.getpid())
end

return M
