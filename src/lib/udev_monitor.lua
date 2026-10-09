-- udev_monitor.lua: monitor de eventos udev vía libudev.
--
-- Se conecta al netlink de udev (libudev lo maneja internamente),
-- filtra por subsystem/devtype, y entrega eventos al event loop
-- del Server vía srv:add_fd. Sin polling.
--
-- Uso:
--   local Udev = require("lib.udev_monitor")
--   local h = Udev.new {
--       srv = srv,
--       subsystem = "block",
--       devtypes  = { "partition", "disk" },
--       callback  = function(action, devtype, devnode, sysname)
--           -- action = "add" | "remove" | "change" | ...
--       end,
--   }
--   -- h:close() al salir
--
-- Requiere libudev.so.1 en el sistema (Void la trae por defecto,
-- la instala elogind o systemd).

local ffi = require("ffi")
local log = require("lib.log")

ffi.cdef[[
    struct udev;
    struct udev_monitor;
    struct udev_device;

    struct udev *udev_new(void);
    struct udev *udev_unref(struct udev *udev);

    struct udev_monitor *udev_monitor_new_from_netlink(
        struct udev *udev, const char *name);
    int udev_monitor_filter_add_match_subsystem_devtype(
        struct udev_monitor *monitor,
        const char *subsystem, const char *devtype);
    int udev_monitor_enable_receiving(struct udev_monitor *monitor);
    int udev_monitor_get_fd(struct udev_monitor *monitor);
    struct udev_device *udev_monitor_receive_device(
        struct udev_monitor *monitor);
    struct udev_monitor *udev_monitor_unref(struct udev_monitor *monitor);

    const char *udev_device_get_action(struct udev_device *udev_device);
    const char *udev_device_get_subsystem(struct udev_device *udev_device);
    const char *udev_device_get_devtype(struct udev_device *udev_device);
    const char *udev_device_get_devnode(struct udev_device *udev_device);
    const char *udev_device_get_sysname(struct udev_device *udev_device);
    const char *udev_device_get_devpath(struct udev_device *udev_device);
    const char *udev_device_get_property_value(
        struct udev_device *udev_device, const char *key);
    struct udev_device *udev_device_unref(struct udev_device *udev_device);
]]

local M = {}

local Handle = {}
Handle.__index = Handle

-- Carga libudev. Prueba varios nombres para portabilidad.
local libudev = nil
local function load_lib()
    if libudev then return libudev end
    local names = { "libudev.so.1", "libudev.so" }
    for _, n in ipairs(names) do
        local ok, lib = pcall(ffi.load, n)
        if ok and lib then
            libudev = lib
            return libudev
        end
    end
    return nil
end

function Handle:close()
    if self.fd then self.fd = nil end
    if self.monitor then
        libudev.udev_monitor_unref(self.monitor)
        self.monitor = nil
    end
    if self.udev then
        libudev.udev_unref(self.udev)
        self.udev = nil
    end
end

-- Lee todos los eventos pendientes del monitor y llama al callback.
-- El fd de udev siempre devuelve 1 solo device por llamada a
-- receive_device, pero el socket puede tener varios encolados.
local function drain(self)
    while true do
        local dev = libudev.udev_monitor_receive_device(self.monitor)
        if dev == nil then break end
        local action   = libudev.udev_device_get_action(dev)
        local devtype  = libudev.udev_device_get_devtype(dev)
        local devnode  = libudev.udev_device_get_devnode(dev)
        local sysname  = libudev.udev_device_get_sysname(dev)
        local ok, err = pcall(self.callback,
            action and ffi.string(action) or nil,
            devtype and ffi.string(devtype) or nil,
            devnode and ffi.string(devnode) or nil,
            sysname and ffi.string(sysname) or nil)
        libudev.udev_device_unref(dev)
        if not ok then
            log.warn("udev", "callback fallo: %s", tostring(err))
        end
    end
end

-- opts:
--   srv        : Server del toolkit (para add_fd).
--   subsystem  : "block", "usb", "net", ...
--   devtypes   : array de devtypes (ej { "partition", "disk" }).
--                Si nil, se usa devtype = nil (todos).
--   callback   : function(action, devtype, devnode, sysname)
function M.new(opts)
    opts = opts or {}
    local lib = load_lib()
    if not lib then
        log.warn("udev", "libudev no disponible")
        return nil, "libudev no disponible"
    end
    if not (opts.srv and opts.callback) then
        return nil, "falta srv o callback"
    end

    local udev = libudev.udev_new()
    if udev == nil then
        return nil, "udev_new() fallo"
    end

    local mon = libudev.udev_monitor_new_from_netlink(udev, "udev")
    if mon == nil then
        libudev.udev_unref(udev)
        return nil, "udev_monitor_new_from_netlink() fallo"
    end

    -- Filtros. Si devtypes vacío, agregamos uno con devtype nil
    -- (matchea todos los devtypes del subsystem).
    local subsys = opts.subsystem or "block"
    local dts = opts.devtypes
    if not dts or #dts == 0 then
        libudev.udev_monitor_filter_add_match_subsystem_devtype(
            mon, subsys, nil)
    else
        for _, dt in ipairs(dts) do
            libudev.udev_monitor_filter_add_match_subsystem_devtype(
                mon, subsys, dt)
        end
    end

    if libudev.udev_monitor_enable_receiving(mon) < 0 then
        libudev.udev_monitor_unref(mon)
        libudev.udev_unref(udev)
        return nil, "udev_monitor_enable_receiving() fallo"
    end

    local fd = libudev.udev_monitor_get_fd(mon)
    if fd < 0 then
        libudev.udev_monitor_unref(mon)
        libudev.udev_unref(udev)
        return nil, "udev_monitor_get_fd() fallo"
    end

    local self = setmetatable({}, Handle)
    self.udev     = udev
    self.monitor  = mon
    self.fd       = fd
    self.callback = opts.callback

    opts.srv:add_fd(fd, function() drain(self) end)

    log.info("udev", "monitor activo (subsystem=%s, fd=%d)", subsys, fd)
    return self
end

return M
