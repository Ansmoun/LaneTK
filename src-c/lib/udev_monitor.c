#include "lane/udev_monitor.h"
#include "lane/log.h"

#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

struct udev;
struct udev_monitor;
struct udev_device;

typedef struct udev *(*udev_new_fn)(void);
typedef struct udev *(*udev_unref_fn)(struct udev *);
typedef struct udev_monitor *(*udev_mon_new_fn)(struct udev *,
                                                const char *);
typedef int (*udev_mon_filter_fn)(struct udev_monitor *, const char *,
                                  const char *);
typedef int (*udev_mon_enable_fn)(struct udev_monitor *);
typedef int (*udev_mon_fd_fn)(struct udev_monitor *);
typedef struct udev_device *(*udev_mon_recv_fn)(struct udev_monitor *);
typedef struct udev_monitor *(*udev_mon_unref_fn)(struct udev_monitor *);
typedef const char *(*udev_dev_get_fn)(struct udev_device *);
typedef struct udev_device *(*udev_dev_unref_fn)(struct udev_device *);

typedef struct {
    udev_new_fn new;
    udev_unref_fn unref;
    udev_mon_new_fn mon_new;
    udev_mon_filter_fn mon_filter;
    udev_mon_enable_fn mon_enable;
    udev_mon_fd_fn mon_fd;
    udev_mon_recv_fn mon_recv;
    udev_mon_unref_fn mon_unref;
    udev_dev_get_fn dev_action;
    udev_dev_get_fn dev_devtype;
    udev_dev_get_fn dev_devnode;
    udev_dev_get_fn dev_sysname;
    udev_dev_unref_fn dev_unref;
} udev_api;

struct lane_udev {
    void *so;
    struct udev *udev;
    struct udev_monitor *mon;
    udev_api api;
    lane_udev_cb cb;
    void *ud;
    int fd;
    int fd_handle;
    lane_server *srv;
};

static int udev_load(udev_api *api, void **so_out)
{
    static const char *names[] = { "libudev.so.1", "libudev.so", NULL };
    for (int i = 0; names[i]; i++) {
        void *so = dlopen(names[i], RTLD_LAZY);
        if (!so) continue;
        api->new = (udev_new_fn)dlsym(so, "udev_new");
        api->unref = (udev_unref_fn)dlsym(so, "udev_unref");
        api->mon_new =
            (udev_mon_new_fn)dlsym(so, "udev_monitor_new_from_netlink");
        api->mon_filter = (udev_mon_filter_fn)dlsym(
            so, "udev_monitor_filter_add_match_subsystem_devtype");
        api->mon_enable =
            (udev_mon_enable_fn)dlsym(so, "udev_monitor_enable_receiving");
        api->mon_fd =
            (udev_mon_fd_fn)dlsym(so, "udev_monitor_get_fd");
        api->mon_recv =
            (udev_mon_recv_fn)dlsym(so, "udev_monitor_receive_device");
        api->mon_unref =
            (udev_mon_unref_fn)dlsym(so, "udev_monitor_unref");
        api->dev_action =
            (udev_dev_get_fn)dlsym(so, "udev_device_get_action");
        api->dev_devtype =
            (udev_dev_get_fn)dlsym(so, "udev_device_get_devtype");
        api->dev_devnode =
            (udev_dev_get_fn)dlsym(so, "udev_device_get_devnode");
        api->dev_sysname =
            (udev_dev_get_fn)dlsym(so, "udev_device_get_sysname");
        api->dev_unref =
            (udev_dev_unref_fn)dlsym(so, "udev_device_unref");
        if (api->new && api->unref && api->mon_new && api->mon_filter &&
            api->mon_enable && api->mon_fd && api->mon_recv &&
            api->mon_unref && api->dev_action && api->dev_devtype &&
            api->dev_devnode && api->dev_sysname && api->dev_unref) {
            *so_out = so;
            return 0;
        }
        dlclose(so);
    }
    return -1;
}

static void udev_dispatch(lane_server *s, int fd, void *ud)
{
    (void)s;
    (void)fd;
    lane_udev *h = ud;
    for (;;) {
        struct udev_device *dev = h->api.mon_recv(h->mon);
        if (!dev) break;
        const char *action = h->api.dev_action(dev);
        const char *devtype = h->api.dev_devtype(dev);
        const char *devnode = h->api.dev_devnode(dev);
        const char *sysname = h->api.dev_sysname(dev);
        if (h->cb) {
            h->cb(action, devtype, devnode, sysname, h->ud);
        }
        h->api.dev_unref(dev);
    }
}

lane_udev *lane_udev_monitor_new(lane_server *s, const char *subsystem,
                                 const char *devtype, lane_udev_cb cb,
                                 void *ud)
{
    if (!s || !cb) return NULL;
    lane_udev *h = calloc(1, sizeof *h);
    if (!h) return NULL;
    if (udev_load(&h->api, &h->so) != 0) {
        LANE_LOGW("udev", "libudev no disponible: monitor desactivado");
        free(h);
        return NULL;
    }
    h->udev = h->api.new();
    if (!h->udev) {
        dlclose(h->so);
        free(h);
        return NULL;
    }
    h->mon = h->api.mon_new(h->udev, "udev");
    if (!h->mon) {
        h->api.unref(h->udev);
        dlclose(h->so);
        free(h);
        return NULL;
    }
    if (subsystem && *subsystem) {
        h->api.mon_filter(h->mon, subsystem, devtype);
    }
    if (h->api.mon_enable(h->mon) < 0) {
        LANE_LOGW("udev", "no se pudo habilitar la recepcion");
        h->api.mon_unref(h->mon);
        h->api.unref(h->udev);
        dlclose(h->so);
        free(h);
        return NULL;
    }
    h->cb = cb;
    h->ud = ud;
    h->srv = s;
    h->fd = h->api.mon_fd(h->mon);
    h->fd_handle = lane_server_add_fd(s, h->fd, udev_dispatch, h);
    if (h->fd_handle < 0) {
        h->api.mon_unref(h->mon);
        h->api.unref(h->udev);
        dlclose(h->so);
        free(h);
        return NULL;
    }
    LANE_LOGI("udev", "monitor activo (subsystem=%s, fd=%d)",
              subsystem ? subsystem : "*", h->fd);
    return h;
}

void lane_udev_close(lane_udev *h)
{
    if (!h) return;
    if (h->fd_handle >= 0) lane_server_del_fd(h->srv, h->fd_handle);
    if (h->mon) h->api.mon_unref(h->mon);
    if (h->udev) h->api.unref(h->udev);
    if (h->so) dlclose(h->so);
    free(h);
}

int lane_udev_fd(const lane_udev *h)
{
    return h ? h->fd : -1;
}
