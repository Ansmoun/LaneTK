#include "lane/autostart.h"
#include "lane/log.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <xcb/xcb.h>
#include <unistd.h>

int lane_autostart_wait_x(const char *disp, int timeout_ms)
{
    long remaining = timeout_ms > 0 ? timeout_ms : 10000;
    for (;;) {
        xcb_connection_t *c = xcb_connect(disp, NULL);
        int err = (!c || xcb_connection_has_error(c));
        if (c) xcb_disconnect(c);
        if (!err) return 1;
        if (remaining <= 0) return 0;
        long step = remaining < 200 ? remaining : 200;
        struct timespec ts = { .tv_sec = 0, .tv_nsec = step * 1000000L };
        nanosleep(&ts, NULL);
        remaining -= step;
    }
}

static void spawn_daemon(const char *name, const char *cmd)
{
    char logpath[128];
    snprintf(logpath, sizeof logpath, "/tmp/lanetk-%.64s.log",
             name ? name : "daemon");
    pid_t pid = fork();
    if (pid < 0) {
        LANE_LOGE("autostart", "%s: fork fallo (errno=%d)", name, errno);
        return;
    }
    if (pid == 0) {
        setsid();
        signal(SIGHUP, SIG_IGN);
        int devnull = open("/dev/null", O_RDONLY);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            if (devnull > STDERR_FILENO) close(devnull);
        }
        int logfd = open(logpath, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (logfd >= 0) {
            dup2(logfd, STDOUT_FILENO);
            dup2(logfd, STDERR_FILENO);
            if (logfd > STDERR_FILENO) close(logfd);
        }
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
    LANE_LOGI("autostart", "%s lanzado (pid=%d, log=%s)", name, (int)pid,
              logpath);
}

int lane_autostart_run(const lane_autostart_entry *entries, int n)
{
    if (!entries || n <= 0) return 0;
    int launched = 0;
    for (int i = 0; i < n; i++) {
        const lane_autostart_entry *e = &entries[i];
        if (!e->cmd || !*e->cmd) continue;
        if (e->wait_x) {
            if (!lane_autostart_wait_x(NULL, 10000)) {
                LANE_LOGE("autostart", "%s: timeout esperando X",
                          e->name ? e->name : "?");
                continue;
            }
        }
        if (e->delay_ms > 0) {
            struct timespec ts = { .tv_sec = e->delay_ms / 1000,
                                   .tv_nsec = (e->delay_ms % 1000) * 1000000L };
            nanosleep(&ts, NULL);
        }
        spawn_daemon(e->name, e->cmd);
        launched++;
    }
    return launched;
}

/* ---------- autostart spec XDG (B10) ---------- */

#define XDG_MAX 64

typedef struct {
    char exec[512];
    int hidden;
    int disabled;
    int only_ok;
    int not_ok;
} xdg_entry;

static void xdg_str_trim(char *s)
{
    size_t n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' ||
                 s[n - 1] == '\t'))
        s[--n] = '\0';
}

static int xdg_list_has(const char *val, const char *needle)
{
    char tmp[256];
    snprintf(tmp, sizeof tmp, "%s", val);
    char *save = NULL;
    for (char *tok = strtok_r(tmp, ";,", &save); tok;
         tok = strtok_r(NULL, ";,", &save)) {
        if (!strcasecmp(tok, needle)) return 1;
    }
    return 0;
}

static void xdg_parse(const char *path, xdg_entry *e)
{
    FILE *f = fopen(path, "r");
    char line[1024];
    int in_entry = 0;

    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char *nl = line;
        while (*nl == ' ' || *nl == '\t') nl++;
        if (*nl == '\0' || *nl == '#') continue;
        if (*nl == '[') {
            in_entry = strncmp(nl, "[Desktop Entry]", 15) == 0;
            continue;
        }
        if (!in_entry) continue;
        char *eq = strchr(nl, '=');
        if (!eq) continue;
        *eq = '\0';
        char *val = eq + 1;
        xdg_str_trim(val);
        if (!strcmp(nl, "Exec")) {
            snprintf(e->exec, sizeof e->exec, "%s", val);
        } else if (!strcmp(nl, "Hidden") &&
                   strncasecmp(val, "true", 4) == 0) {
            e->hidden = 1;
        } else if (!strcmp(nl, "X-GNOME-Autostart-enabled") &&
                   strncasecmp(val, "false", 5) == 0) {
            e->disabled = 1;
        } else if (!strcmp(nl, "OnlyShowIn")) {
            e->only_ok = xdg_list_has(val, "LANE");
        } else if (!strcmp(nl, "NotShowIn")) {
            e->not_ok = !xdg_list_has(val, "LANE");
        }
    }
    fclose(f);
}

static int xdg_scan(const char *dir, char seen[][128], int *nseen)
{
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *de;
    int launched = 0;
    char path[1024];

    while ((de = readdir(d))) {
        size_t len = strlen(de->d_name);
        if (len < 8 || len >= 128 ||
            strcmp(de->d_name + len - 8, ".desktop") != 0)
            continue;

        int dup = 0;
        for (int i = 0; i < *nseen; i++) {
            if (!strcmp(seen[i], de->d_name)) {
                dup = 1;
                break;
            }
        }
        if (dup) continue;
        snprintf(seen[*nseen], 128, "%.127s", de->d_name);
        (*nseen)++;

        snprintf(path, sizeof path, "%.500s/%.100s", dir, de->d_name);
        xdg_entry e;
        memset(&e, 0, sizeof e);
        e.only_ok = -1;
        e.not_ok = -1;
        xdg_parse(path, &e);
        if (!e.exec[0] || e.hidden || e.disabled) continue;
        if (e.only_ok == 0) continue;
        if (e.not_ok == 0) continue;

        de->d_name[len - 8] = '\0';
        spawn_daemon(de->d_name, e.exec);
        launched++;
    }
    closedir(d);
    return launched;
}

int lane_autostart_xdg(const char *user_dir, const char *system_dir)
{
    char udir[512], sdir[512];

    if (user_dir && *user_dir) {
        snprintf(udir, sizeof udir, "%s", user_dir);
    } else {
        const char *home = getenv("HOME");
        snprintf(udir, sizeof udir, "%.400s/.config/autostart",
                 home && *home ? home : "/nonexistent");
    }
    snprintf(sdir, sizeof sdir, "%s",
             system_dir && *system_dir ? system_dir : "/etc/xdg/autostart");

    char seen[XDG_MAX][128];
    int nseen = 0;
    int launched = xdg_scan(udir, seen, &nseen);
    launched += xdg_scan(sdir, seen, &nseen);
    return launched;
}
