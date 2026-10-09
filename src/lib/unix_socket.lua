-- unix_socket.lua: servidor y cliente de sockets Unix (AF_UNIX, STREAM).
--
-- Diseñado para el toolkit: server no bloqueante integrado con el
-- event loop de Server (vía srv:add_fd). Client bloqueante simple,
-- pensado para procesos one-shot que consultan al server.
--
-- Uso server:
--   local US = require("lib.unix_socket")
--   local srv_sock = US.server {
--       srv   = srv,             -- Server del toolkit
--       path  = "/run/user/1000/lane-bar.sock",
--       handler = function(cmd, args)
--           if cmd == "start-pos" then
--               return string.format("%d %d %d %d", x, y, w, h)
--           end
--           return nil, "unknown command"
--       end,
--   }
--   -- srv_sock:close()
--
-- Uso client:
--   local US = require("lib.unix_socket")
--   local reply, err = US.client {
--       path = "/run/user/1000/lane-bar.sock",
--       cmd  = "start-pos",
--   }

local ffi = require("ffi")
local bit = require("bit")
local log = require("lib.log")

ffi.cdef[[
    typedef unsigned int  socklen_t;
    typedef unsigned short sa_family_t;

    struct sockaddr_un {
        sa_family_t sun_family;
        char        sun_path[108];
    };
    struct sockaddr {
        sa_family_t sa_family;
        char        sa_data[14];
    };

    int socket(int domain, int type, int protocol);
    int bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
    int listen(int sockfd, int backlog);
    int accept(int sockfd, struct sockaddr *addr, socklen_t *addrlen);
    int unlink(const char *pathname);
    int close(int fd);
    long read(int fd, void *buf, unsigned long count);
    long write(int fd, const void *buf, unsigned long count);
    int fcntl(int fd, int cmd, ...);
]]

-- Ignorar SIGPIPE. Escribir a un socket que el cliente ya cerró es
-- normal en un servidor: el kernel manda SIGPIPE y, sin handler,
-- mata el proceso silenciosamente. Con SIG_IGN, write() devuelve
-- EPIPE y el servidor sigue vivo.
ffi.cdef[[
    typedef void (*sighandler_t)(int);
    sighandler_t signal(int signum, sighandler_t handler);
]]
do
    local SIGPIPE = 13
    local SIG_IGN = ffi.cast("sighandler_t", 1)
    ffi.C.signal(SIGPIPE, SIG_IGN)
end

local AF_UNIX     = 1
local SOCK_STREAM = 1
local SOCK_NONBLOCK = 0x800   -- x86_64 Linux

local M = {}

-- ─────────────────────────────────────────────────────────────────
-- Server
-- ─────────────────────────────────────────────────────────────────

local Server = {}
Server.__index = Server

function Server:close()
    if self.fd and self.fd >= 0 then
        ffi.C.close(self.fd)
        self.fd = nil
    end
    if self.path then
        ffi.C.unlink(self.path)
        self.path = nil
    end
end

-- Acepta todas las conexiones pendientes. Por cada una: lee una
-- línea, llama handler(cmd, args), escribe respuesta + "\n" y cierra.
local function on_accept(listen_fd, handler)
    while true do
        local client_fd = ffi.C.accept(listen_fd, nil, nil)
        if client_fd < 0 then
            -- EAGAIN: no hay más conexiones pendientes. Normal.
            return
        end
        -- Leer hasta 4 KB (una línea de comando).
        local buf = ffi.new("char[4096]")
        local n = ffi.C.read(client_fd, buf, 4095)
        if n > 0 then
            local raw = ffi.string(buf, n)
            -- Tomar la primera línea, ignorar el resto.
            local line = raw:match("^([^\n]*)") or raw
            -- Parsear: "cmd arg1 arg2" o "cmd".
            local cmd, args = line:match("^(%S+)%s*(.*)$")
            cmd = cmd or ""
            args = args or ""
            local ok, reply, herr = pcall(handler, cmd, args)
            if not ok then
                reply = "error: " .. tostring(reply)
            elseif reply == nil then
                reply = "error: " .. tostring(herr or "sin respuesta")
            end
            reply = tostring(reply or "")
            if reply:sub(-1) ~= "\n" then reply = reply .. "\n" end
            ffi.C.write(client_fd, reply, #reply)
        end
        ffi.C.close(client_fd)
    end
end

-- Crea el socket, lo bindea, lo pone en listen y lo registra con
-- Server:add_fd. Devuelve un handle con :close().
--
-- path: ruta del socket (ej /run/user/1000/lane-bar.sock).
-- handler: function(cmd, args) -> reply_string, err_string
function M.server(opts)
    local srv     = opts.srv
    local path    = opts.path
    local handler = opts.handler
    if not (srv and path and handler) then
        error("unix_socket.server: falta srv, path o handler")
    end

    -- Borrar socket previo si quedó de un crash.
    ffi.C.unlink(path)

    local fd = ffi.C.socket(AF_UNIX, bit.bor(SOCK_STREAM, SOCK_NONBLOCK), 0)
    if fd < 0 then
        error("unix_socket.server: socket() fallo")
    end

    local addr = ffi.new("struct sockaddr_un")
    addr.sun_family = AF_UNIX
    ffi.copy(addr.sun_path, path)

    if ffi.C.bind(fd, ffi.cast("struct sockaddr*", addr),
                  ffi.sizeof("struct sockaddr_un")) < 0 then
        ffi.C.close(fd)
        error("unix_socket.server: bind() fallo en " .. path)
    end

    if ffi.C.listen(fd, 8) < 0 then
        ffi.C.close(fd)
        ffi.C.unlink(path)
        error("unix_socket.server: listen() fallo")
    end

    local self = setmetatable({}, Server)
    self.fd   = fd
    self.path = path

    -- Registrar con el event loop del server.
    srv:add_fd(fd, function()
        on_accept(fd, handler)
    end)

    log.info("unix_socket", "escuchando en %s (fd=%d)", path, fd)
    return self
end

-- ─────────────────────────────────────────────────────────────────
-- Client
-- ─────────────────────────────────────────────────────────────────

-- Envía cmd al server y devuelve la respuesta (una línea sin \n).
-- Bloqueante. Devuelve nil, err si algo falla.
--
-- timeout_ms: opcional, no implementado por ahora (bloqueante puro).
function M.client(opts)
    local path = opts.path
    local cmd  = opts.cmd or "ping"
    if not path then return nil, "falta path" end

    local fd = ffi.C.socket(AF_UNIX, SOCK_STREAM, 0)
    if fd < 0 then return nil, "socket() fallo" end

    local addr = ffi.new("struct sockaddr_un")
    addr.sun_family = AF_UNIX
    ffi.copy(addr.sun_path, path)

    if ffi.C.bind and false then end  -- no-op, para que se vea que no bindeamos

    -- connect() no está en cdef, hay que agregarlo.
    -- Por ahora usamos el truco: bindeamos a un path anónimo y connect.
    ffi.cdef[[int connect(int sockfd, const struct sockaddr *addr, socklen_t addrlen);]]

    if ffi.C.connect(fd, ffi.cast("struct sockaddr*", addr),
                     ffi.sizeof("struct sockaddr_un")) < 0 then
        ffi.C.close(fd)
        return nil, "connect() fallo (servidor no escuchando?)"
    end

    local msg = cmd .. "\n"
    ffi.C.write(fd, msg, #msg)

    local buf = ffi.new("char[4096]")
    local n = ffi.C.read(fd, buf, 4095)
    ffi.C.close(fd)

    if n <= 0 then return nil, "sin respuesta" end
    local reply = ffi.string(buf, n)
    return (reply:gsub("%s+$", ""))
end

return M
