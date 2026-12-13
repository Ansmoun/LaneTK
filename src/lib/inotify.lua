-- inotify.lua: observador de archivos vía inotify(7).
--
-- Se integra con el event loop del Server (srv:add_fd). Sirve para
-- detectar cambios en archivos que no se pueden observar con
-- PropertyNotify de X11 (por ejemplo /proc/self/mounts).
--
-- Uso:
--   local INotify = require("lib.inotify")
--   local h = INotify.watch {
--       srv   = srv,
--       path  = "/proc/self/mounts",
--       mask  = INotify.MASK.MODIFY,
--       callback = function()
--           -- se llama cuando el archivo cambia
--       end,
--   }
--   -- h:close()

local ffi = require("ffi")
local bit = require("bit")
local log = require("lib.log")

ffi.cdef[[
    int inotify_init1(int flags);
    int inotify_add_watch(int fd, const char *pathname, uint32_t mask);
    int inotify_rm_watch(int fd, int wd);
    long read(int fd, void *buf, unsigned long count);
    int close(int fd);
]]

local IN_NONBLOCK = 0x00000800
local IN_CLOEXEC  = 0x00080000

local M = {}

M.MASK = {
    ACCESS      = 0x00000001,
    MODIFY      = 0x00000002,
    ATTRIB      = 0x00000004,
    CLOSE_WRITE = 0x00000008,
    CLOSE_NOWRITE = 0x00000010,
    OPEN        = 0x00000020,
    MOVED_FROM  = 0x00000040,
    MOVED_TO    = 0x00000080,
    CREATE      = 0x00000100,
    DELETE      = 0x00000200,
    DELETE_SELF = 0x00000400,
    MOVE_SELF   = 0x00000800,
}

local Handle = {}
Handle.__index = Handle

function Handle:close()
    if self.fd and self.fd >= 0 then
        if self.wd then ffi.C.inotify_rm_watch(self.fd, self.wd) end
        -- Dar de baja el fd del server ANTES de cerrarlo. Sin esto
        -- el fd muerto queda en el poll: POLLNVAL en cada vuelta y
        -- el loop gira al 100% de CPU (misma leccion que
        -- Server:remove_fd documenta).
        if self.srv then self.srv:remove_fd(self.fd) end
        ffi.C.close(self.fd)
        self.fd = nil
    end
end

-- Estructura de un evento inotify (copiada de linux/inotify.h).
ffi.cdef[[
    struct inotify_event {
        int      wd;
        uint32_t mask;
        uint32_t cookie;
        uint32_t len;
        char     name[];
    };
]]

local function drain(self)
    local buf = ffi.new("char[4096]")
    while true do
        local n = ffi.C.read(self.fd, buf, 4096)
        if n <= 0 then break end
        -- Parsear todos los eventos del buffer. El callback recibe
        -- el nombre del archivo (o nil para eventos sin nombre, por
        -- ejemplo sobre el propio directorio vigilado). Los
        -- consumidores que no lo necesitan lo ignoran.
        local off = 0
        while off < n do
            local ev = ffi.cast("struct inotify_event*", buf + off)
            local evlen = 16 + ev.len
            local name
            if ev.len > 0 then
                name = ffi.string(ev.name)
            end
            local ok, err = pcall(self.callback, name)
            if not ok then
                log.warn("inotify", "callback fallo: %s", tostring(err))
            end
            off = off + evlen
        end
    end
end

-- opts:
--   srv      : Server del toolkit.
--   path     : ruta del archivo a observar.
--   mask     : OR de M.MASK.* (default: MODIFY | CLOSE_WRITE).
--   callback : function() invocada en cada evento.
function M.watch(opts)
    opts = opts or {}
    if not (opts.srv and opts.path and opts.callback) then
        return nil, "falta srv, path o callback"
    end

    local fd = ffi.C.inotify_init1(
        bit.bor(IN_NONBLOCK, IN_CLOEXEC))
    if fd < 0 then
        return nil, "inotify_init1() fallo"
    end

    local mask = opts.mask or bit.bor(M.MASK.MODIFY, M.MASK.CLOSE_WRITE)
    local wd = ffi.C.inotify_add_watch(fd, opts.path, mask)
    if wd < 0 then
        ffi.C.close(fd)
        return nil, "inotify_add_watch() fallo en " .. opts.path
    end

    local self = setmetatable({}, Handle)
    self.fd       = fd
    self.wd       = wd
    self.path     = opts.path
    self.callback = opts.callback
    self.srv      = opts.srv

    opts.srv:add_fd(fd, function() drain(self) end)
    log.info("inotify", "observando %s (fd=%d, wd=%d)",
        opts.path, fd, wd)
    return self
end

return M
