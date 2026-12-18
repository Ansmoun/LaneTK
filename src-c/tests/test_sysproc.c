#include "lane/autostart.h"
#include "lane/log.h"
#include "lane/poll.h"
#include "lane/reload.h"
#include "lane/server.h"
#include "lane/usock.h"
#include "lane/window.h"
#include "lane/xsessions.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static const char *reply_start_pos(const char *cmd, const char *args,
                                   void *ud, char *errbuf, size_t errsz)
{
    (void)ud;
    (void)errbuf;
    (void)errsz;
    static char buf[128];
    if (strcmp(cmd, "start-pos") == 0) {
        snprintf(buf, sizeof buf, "pos %s", args);
        return buf;
    }
    return NULL;
}

static const char *reply_echo(const char *cmd, const char *args,
                              void *ud, char *errbuf, size_t errsz)
{
    (void)ud;
    (void)errbuf;
    (void)errsz;
    static char buf[256];
    if (strcmp(cmd, "echo") == 0) {
        snprintf(buf, sizeof buf, "%s", args);
        return buf;
    }
    return NULL;
}

static int usock_raw_roundtrip(const char *path, const char *request,
                               char *reply, size_t replysz)
{
    lane_usock *u = lane_usock_server_manual(path, reply_start_pos, NULL);
    if (!u) return -1;
    int cfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (cfd < 0) {
        lane_usock_close(u);
        return -1;
    }
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof addr.sun_path, "%s", path);
    if (connect(cfd, (struct sockaddr *)&addr, sizeof addr) < 0) {
        close(cfd);
        lane_usock_close(u);
        return -1;
    }
    char msg[256];
    snprintf(msg, sizeof msg, "%s\n", request);
    ssize_t wr = write(cfd, msg, strlen(msg));
    if (wr < 0) {
        close(cfd);
        lane_usock_close(u);
        return -1;
    }
    struct pollfd pfd = { .fd = lane_usock_fd(u), .events = POLLIN,
                          .revents = 0 };
    if (poll(&pfd, 1, 2000) <= 0) {
        close(cfd);
        lane_usock_close(u);
        return -1;
    }
    lane_usock_dispatch(u);
    ssize_t n = read(cfd, reply, replysz - 1);
    close(cfd);
    lane_usock_close(u);
    if (n <= 0) return -1;
    reply[n] = '\0';
    return 0;
}

static int reload_hits;
static void reload_cb(void *ud)
{
    (void)ud;
    reload_hits++;
}

static void reload_kill_cb(lane_server *s, void *ud)
{
    (void)ud;
    (void)s;
    kill(getpid(), SIGUSR1);
}

static void stop_cb(lane_server *s, void *ud)
{
    (void)ud;
    lane_server_stop(s);
}

static void write_file(const char *path, const char *content)
{
    FILE *f = fopen(path, "w");
    if (!f) return;
    fputs(content, f);
    fclose(f);
}

static int test_xsessions(void)
{
    char tmpl[] = "/tmp/lane-xsessions-XXXXXX";
    char *home = mkdtemp(tmpl);
    if (!home) return -1;
    char dir[256];
    snprintf(dir, sizeof dir, "%s/.local/share/xsessions", home);
    char aux[256];
    snprintf(aux, sizeof aux, "%s/.local", home);
    mkdir(aux, 0755);
    snprintf(aux, sizeof aux, "%s/.local/share", home);
    mkdir(aux, 0755);
    if (mkdir(dir, 0755) != 0 && errno != EEXIST) return -1;
    char p[512];

    snprintf(p, sizeof p, "%s/bspwm.desktop", dir);
    write_file(p,
        "[Desktop Entry]\n"
        "Name=BSPWM (fast)\n"
        "Exec=bspwm\n"
        "Comment=Tile WM\\nline2\n"
        "Type=Application\n");
    snprintf(p, sizeof p, "%s/hidden.desktop", dir);
    write_file(p,
        "[Desktop Entry]\nName=Hidden\nExec=x\nType=Application\nHidden=true\n");
    snprintf(p, sizeof p, "%s/nodisp.desktop", dir);
    write_file(p,
        "[Desktop Entry]\nName=NoDisp\nExec=x\nType=Application\nNoDisplay=true\n");
    snprintf(p, sizeof p, "%s/noexec.desktop", dir);
    write_file(p, "[Desktop Entry]\nName=NoExec\nType=Application\n");
    snprintf(p, sizeof p, "%s/badtype.desktop", dir);
    write_file(p, "[Desktop Entry]\nName=BadType\nExec=x\nType=Link\n");

    setenv("HOME", home, 1);
    lane_xsession_list *l = lane_xsessions_list();
    if (!l) return -1;

    int saw_bspwm = 0;
    for (int i = 0; i < l->n; i++) {
        lane_xsession *s = &l->items[i];
        if (strcmp(s->id, "bspwm") == 0) {
            saw_bspwm = 1;
            if (strcmp(s->name, "BSPWM") != 0) saw_bspwm = -1;
        }
        if (strcmp(s->id, "hidden") == 0 ||
            strcmp(s->id, "nodisp") == 0 ||
            strcmp(s->id, "noexec") == 0 ||
            strcmp(s->id, "badtype") == 0) {
            saw_bspwm = -2;
        }
    }
    /* Orden por nombre, case-insensitive. */
    for (int i = 1; i < l->n; i++) {
        if (strcasecmp(l->items[i - 1].name, l->items[i].name) > 0)
            saw_bspwm = -3;
    }
    lane_xsessions_free(l);

    const char *cmd = lane_xsessions_build_command("bspwm");
    const char *bad = lane_xsessions_build_command("no-existe-xyz");
    int ok = saw_bspwm == 1 && cmd && strcmp(cmd, "startx") == 0 && !bad;
    return ok ? 0 : -1;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    /* poll: pipe legible + timeout */
    int a[2], b[2];
    CHECK(pipe(a) == 0);
    CHECK(pipe(b) == 0);
    int broken = -1;
    CHECK(lane_poll_wait_readable(a[0], 10, &broken) == 0 && broken == 0);
    CHECK(write(a[1], "x", 1) == 1);
    CHECK(lane_poll_wait_readable(a[0], 10, &broken) == 1 && broken == 0);
    close(a[0]);
    CHECK(lane_poll_wait_readable(a[0], 10, &broken) >= 0);
    CHECK(broken == 1);

    /* poll multi: listos + first_broken solo para el fd 0.
     * Nota: Linux ignora fds negativos en poll (revents=0); un fd
     * CERRADO si reporta POLLNVAL. */
    int dead = open("/dev/null", O_RDONLY);
    close(dead);
    int ready_fds[3] = { dead, b[0], b[0] };
    lane_poll_fdres res[3];
    int any = -1, first_br = -1;
    CHECK(write(b[1], "y", 1) == 1);
    CHECK(lane_poll_wait_multi(ready_fds, 3, 10, res, &any,
                               &first_br) == 0);
    CHECK(any == 1);
    CHECK(first_br == 1);
    CHECK(res[0].broken == 1);
    CHECK(res[1].ready == 1 && res[1].broken == 0);
    close(b[0]);
    close(b[1]);

    /* reload: matcher de cmdline */
    CHECK(lane_reload_cmdline_matches("sh\0-c\0lua53 apps/foo.lua\0", 24));
    CHECK(!lane_reload_cmdline_matches("sh\0-c\0apps/foo.sh\0", 19));
    CHECK(!lane_reload_cmdline_matches("", 0));

    /* usock: roundtrip crudo + error path */
    char reply[256];
    CHECK(usock_raw_roundtrip("/tmp/lane-test-usock1.sock", "start-pos 1 2 3",
                              reply, sizeof reply) == 0);
    CHECK(strcmp(reply, "pos 1 2 3\n") == 0);
    CHECK(usock_raw_roundtrip("/tmp/lane-test-usock1.sock", "desconocido",
                              reply, sizeof reply) == 0);
    CHECK(strncmp(reply, "error:", 6) == 0);

    /* usock: cliente end-to-end contra server en un hijo */
    const char *sock2 = "/tmp/lane-test-usock2.sock";
    unlink(sock2);
    pid_t child = fork();
    if (child == 0) {
        lane_usock *u = lane_usock_server_manual(sock2, reply_echo, NULL);
        if (!u) _exit(2);
        int replied = 0;
        for (int i = 0; i < 30 && !replied; i++) {
            struct pollfd pfd = { .fd = lane_usock_fd(u), .events = POLLIN,
                                  .revents = 0 };
            if (poll(&pfd, 1, 100) > 0) {
                lane_usock_dispatch(u);
                replied = 1;
            }
        }
        lane_usock_close(u);
        _exit(replied ? 0 : 1);
    }
    CHECK(child > 0);
    if (child > 0) {
        usleep(150000);
        char err[128];
        char *r = lane_usock_client(sock2, "echo hola-mundo", 3000, err,
                                    sizeof err);
        CHECK(r != NULL);
        if (r) {
            CHECK(strcmp(r, "hola-mundo") == 0);
            free(r);
        }
        int st = 0;
        waitpid(child, &st, 0);
        CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 0);
    }

    /* xsessions: parser, filtros, orden, build_command */
    CHECK(test_xsessions() == 0);

    /* autostart: spawn con log */
    unlink("/tmp/lanetk-test-daemon.log");
    lane_autostart_entry entries[2] = {
        { .name = "test-daemon", .cmd = "echo autostart-ok", .delay_ms = 0,
          .wait_x = 0 },
        { .name = "vacio", .cmd = NULL, .delay_ms = 0, .wait_x = 0 },
    };
    CHECK(lane_autostart_run(entries, 2) == 1);
    usleep(300000);
    FILE *logf = fopen("/tmp/lanetk-test-daemon.log", "r");
    CHECK(logf != NULL);
    if (logf) {
        char line[128] = { 0 };
        CHECK(fgets(line, sizeof line, logf) != NULL);
        CHECK(strstr(line, "autostart-ok") != NULL);
        fclose(logf);
    }

    /* autostart XDG (B10): filtros del spec y override user>system */
    {
        char udir[128], sdir[128], s[340];
        unlink("/tmp/lanetk-normal.log");
        unlink("/tmp/lanetk-override.log");
        unlink("/tmp/lanetk-solo-system.log");
        snprintf(udir, sizeof udir, "/tmp/lane-xdg-u-%d", (int)getpid());
        snprintf(sdir, sizeof sdir, "/tmp/lane-xdg-s-%d", (int)getpid());
        mkdir(udir, 0755);
        mkdir(sdir, 0755);

        FILE *f;
        f = fopen((snprintf(s, sizeof s, "%s/normal.desktop", udir), s), "w");
        if (f) {
            fputs("[Desktop Entry]\nExec=echo xdg-normal\n", f);
            fclose(f);
        }
        f = fopen((snprintf(s, sizeof s, "%s/hidden.desktop", udir), s), "w");
        if (f) {
            fputs("[Desktop Entry]\nExec=x\nHidden=true\n", f);
            fclose(f);
        }
        f = fopen((snprintf(s, sizeof s, "%s/onlykde.desktop", udir), s), "w");
        if (f) {
            fputs("[Desktop Entry]\nExec=x\nOnlyShowIn=KDE;GNOME;\n", f);
            fclose(f);
        }
        f = fopen((snprintf(s, sizeof s, "%s/notlane.desktop", udir), s), "w");
        if (f) {
            fputs("[Desktop Entry]\nExec=x\nNotShowIn=LANE;KDE;\n", f);
            fclose(f);
        }
        f = fopen((snprintf(s, sizeof s, "%s/gnomeoff.desktop", udir), s), "w");
        if (f) {
            fputs("[Desktop Entry]\nExec=x\nX-GNOME-Autostart-enabled=false\n", f);
            fclose(f);
        }
        f = fopen((snprintf(s, sizeof s, "%s/override.desktop", udir), s), "w");
        if (f) {
            fputs("[Desktop Entry]\nExec=echo xdg-user\n", f);
            fclose(f);
        }
        f = fopen((snprintf(s, sizeof s, "%s/override.desktop", sdir), s), "w");
        if (f) {
            fputs("[Desktop Entry]\nExec=echo xdg-system\n", f);
            fclose(f);
        }
        f = fopen((snprintf(s, sizeof s, "%s/solo-system.desktop", sdir), s), "w");
        if (f) {
            fputs("[Desktop Entry]\nExec=echo xdg-sys-only\n", f);
            fclose(f);
        }

        int n = lane_autostart_xdg(udir, sdir);
        CHECK(n == 3);
        usleep(300000);
        char *ucontent = NULL, *ocontent = NULL;
        FILE *g = fopen("/tmp/lanetk-normal.log", "r");
        if (g) {
            char line[128] = { 0 };
            if (fgets(line, sizeof line, g)) ucontent = strdup(line);
            fclose(g);
        }
        g = fopen("/tmp/lanetk-override.log", "r");
        if (g) {
            char line[128] = { 0 };
            if (fgets(line, sizeof line, g)) ocontent = strdup(line);
            fclose(g);
        }
        CHECK(ucontent && strstr(ucontent, "xdg-normal") != NULL);
        CHECK(ocontent && strstr(ocontent, "xdg-user") != NULL &&
              strstr(ocontent, "xdg-system") == NULL);
        free(ucontent);
        free(ocontent);

        snprintf(s, sizeof s, "rm -rf '%s' '%s'", udir, sdir);
        if (system(s) != 0) {
        }
    }

    /* autostart: wait_x bajo Xvfb (DISPLAY presente) */
    if (getenv("DISPLAY")) {
        CHECK(lane_autostart_wait_x(NULL, 4000) == 1);
        CHECK(lane_autostart_wait_x(":9999", 300) == 0);
    }

    /* reload: install + senal + dispatch por el event loop */
    lane_server *s = lane_server_open(NULL);
    CHECK(s != NULL);
    if (s) {
        CHECK(lane_reload_install(s, reload_cb, NULL) >= 0);
        CHECK(lane_reload_install(s, reload_cb, NULL) >= 0);
        reload_hits = 0;
        /* ventana dummy: exit_on_empty corta el loop sin ventanas */
        lane_win_opts wo;
        memset(&wo, 0, sizeof wo);
        wo.kind = LANE_WIN_MENU;
        wo.w = 10;
        wo.h = 10;
        lane_win *dummy = lane_win_new(s, &wo);
        CHECK(dummy != NULL);
        lane_server_add_timer(s, 30, 1, reload_kill_cb, NULL);
        lane_server_add_timer(s, 400, 1, stop_cb, NULL);
        lane_server_run(s);
        CHECK(reload_hits == 2);
        CHECK(lane_reload_broadcast() >= 0);
        lane_server_free(s);
    }

    printf("test_sysproc: %d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
