#include "lane/power.h"
#include "lane/fs.h"
#include "lane/log.h"
#include "lane/strbuf.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define HELPER_PATH "/usr/local/bin/lane-power-apply"

void lane_power_config_path(char *out, size_t outsz)
{
    const char *env = getenv("LANE_POWER_CONFIG");
    if (env && *env) {
        snprintf(out, outsz, "%s", env);
        return;
    }
    const char *home = getenv("HOME");
    snprintf(out, outsz, "%s/.config/lane/power-modes.conf",
             (home && *home) ? home : "/tmp");
}

static lane_power_mode *add_mode(lane_power_cfg *cfg, const char *id)
{
    lane_power_mode *nm =
        realloc(cfg->modes, ((size_t)cfg->n + 1) * sizeof *cfg->modes);
    if (!nm) return NULL;
    cfg->modes = nm;
    lane_power_mode *m = &cfg->modes[cfg->n++];
    memset(m, 0, sizeof *m);
    m->id = strdup(id ? id : "");
    m->min_perf_pct = -1;
    m->max_perf_pct = -1;
    m->no_turbo = -1;
    return m;
}

lane_power_cfg *lane_power_defaults(void)
{
    lane_power_cfg *cfg = calloc(1, sizeof *cfg);
    if (!cfg) return NULL;
    cfg->active = strdup("balanceado");
    static const struct {
        const char *id, *name, *desc, *gov;
        int minp, maxp, noturbo;
    } defs[] = {
        { "ahorro", "Ahorro",
          "Minimo consumo. Baja el rendimiento y la frecuencia.",
          "powersave", 30, 50, 1 },
        { "balanceado", "Balanceado",
          "Uso diario. Deja que el sistema decida.",
          "schedutil", 30, 100, 1 },
        { "rendimiento", "Rendimiento",
          "Maximo rendimiento, mayor consumo y calor.",
          "performance", 100, 100, 0 },
    };
    for (size_t i = 0; i < sizeof defs / sizeof defs[0]; i++) {
        lane_power_mode *m = add_mode(cfg, defs[i].id);
        if (!m) break;
        m->name = strdup(defs[i].name);
        m->description = strdup(defs[i].desc);
        m->governor = strdup(defs[i].gov);
        m->min_perf_pct = defs[i].minp;
        m->max_perf_pct = defs[i].maxp;
        m->no_turbo = defs[i].noturbo;
    }
    return cfg;
}

static char *trim(char *s)
{
    while (*s == ' ' || *s == '\t') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                     s[n - 1] == '\n' || s[n - 1] == '\r'))
        s[--n] = '\0';
    return s;
}

/* Parser keyfile propio:
 *   active = balanceado
 *   [mode:ahorro]
 *   name = Ahorro
 *   description = ...
 *   governor = powersave
 *   min_perf_pct = 30
 *   max_perf_pct = 50
 *   no_turbo = 1
 *   script = /path
 */
static lane_power_cfg *load_file(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    lane_power_cfg *cfg = calloc(1, sizeof *cfg);
    if (!cfg) {
        fclose(f);
        return NULL;
    }
    lane_power_mode *cur = NULL;
    char *line = NULL;
    size_t cap = 0;
    ssize_t ln;
    while ((ln = getline(&line, &cap, f)) >= 0) {
        char *s = trim(line);
        if (!*s || *s == '#' || *s == ';') continue;
        if (*s == '[') {
            char *end = strchr(s, ']');
            if (!end) continue;
            *end = '\0';
            const char *sec = s + 1;
            if (strncmp(sec, "mode:", 5) == 0) {
                cur = add_mode(cfg, sec + 5);
                if (!cur) break;
            }
            continue;
        }
        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = trim(s);
        char *val = trim(eq + 1);
        if (!cur) {
            if (strcmp(key, "active") == 0) {
                free(cfg->active);
                cfg->active = strdup(val);
            }
            continue;
        }
        if (strcmp(key, "name") == 0) {
            free(cur->name);
            cur->name = strdup(val);
        } else if (strcmp(key, "description") == 0) {
            free(cur->description);
            cur->description = strdup(val);
        } else if (strcmp(key, "governor") == 0) {
            free(cur->governor);
            cur->governor = strdup(val);
        } else if (strcmp(key, "script") == 0) {
            free(cur->script);
            cur->script = strdup(val);
        } else if (strcmp(key, "min_perf_pct") == 0) {
            cur->min_perf_pct = atoi(val);
        } else if (strcmp(key, "max_perf_pct") == 0) {
            cur->max_perf_pct = atoi(val);
        } else if (strcmp(key, "no_turbo") == 0) {
            cur->no_turbo = atoi(val);
        }
    }
    free(line);
    fclose(f);
    if (cfg->n == 0) {
        lane_power_free(cfg);
        return NULL;
    }
    return cfg;
}

lane_power_cfg *lane_power_load(void)
{
    char path[512];
    lane_power_config_path(path, sizeof path);
    lane_power_cfg *cfg = load_file(path);
    if (cfg) return cfg;
    cfg = lane_power_defaults();
    if (!cfg) return NULL;
    char dir[512];
    snprintf(dir, sizeof dir, "%.480s", path);
    char *slash = strrchr(dir, '/');
    if (slash) {
        *slash = '\0';
        char tmp[600];
        snprintf(tmp, sizeof tmp, "%.480s", dir);
        /* mkdir -p */
        for (char *p = tmp + 1; *p; p++) {
            if (*p == '/') {
                *p = '\0';
                mkdir(tmp, 0755);
                *p = '/';
            }
        }
        mkdir(tmp, 0755);
    }
    if (lane_power_save(cfg) != 0)
        LANE_LOGW("power", "no se pudo crear el config default en %s", path);
    return cfg;
}

int lane_power_save(const lane_power_cfg *cfg)
{
    if (!cfg || cfg->n == 0) return -1;
    char path[512];
    lane_power_config_path(path, sizeof path);
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    fprintf(f, "# Config de modos de energia de LANE.\n");
    fprintf(f, "# Editado por lane-control o a mano.\n");
    fprintf(f, "active = %s\n", cfg->active ? cfg->active : "balanceado");
    for (int i = 0; i < cfg->n; i++) {
        lane_power_mode *m = &cfg->modes[i];
        fprintf(f, "\n[mode:%s]\n", m->id);
        if (m->name) fprintf(f, "name = %s\n", m->name);
        if (m->description) fprintf(f, "description = %s\n", m->description);
        if (m->governor) fprintf(f, "governor = %s\n", m->governor);
        if (m->min_perf_pct >= 0)
            fprintf(f, "min_perf_pct = %d\n", m->min_perf_pct);
        if (m->max_perf_pct >= 0)
            fprintf(f, "max_perf_pct = %d\n", m->max_perf_pct);
        if (m->no_turbo >= 0) fprintf(f, "no_turbo = %d\n", m->no_turbo);
        if (m->script) fprintf(f, "script = %s\n", m->script);
    }
    fclose(f);
    return 0;
}

void lane_power_free(lane_power_cfg *cfg)
{
    if (!cfg) return;
    for (int i = 0; i < cfg->n; i++) {
        free(cfg->modes[i].id);
        free(cfg->modes[i].name);
        free(cfg->modes[i].description);
        free(cfg->modes[i].governor);
        free(cfg->modes[i].script);
    }
    free(cfg->modes);
    free(cfg->active);
    free(cfg);
}

const lane_power_mode *lane_power_find(const lane_power_cfg *cfg,
                                       const char *id)
{
    if (!cfg || !id) return NULL;
    for (int i = 0; i < cfg->n; i++)
        if (cfg->modes[i].id && strcmp(cfg->modes[i].id, id) == 0)
            return &cfg->modes[i];
    return NULL;
}

void lane_power_detect(lane_power_state *out)
{
    memset(out, 0, sizeof *out);
    out->min_perf_pct = -1;
    out->max_perf_pct = -1;
    out->no_turbo = -1;
    const char *gov_path =
        "/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor";
    FILE *f = fopen(gov_path, "r");
    if (f) {
        if (fgets(out->governor, sizeof out->governor, f)) {
            char *g = trim(out->governor);
            if (g != out->governor)
                memmove(out->governor, g, strlen(g) + 1);
        }
        fclose(f);
    }
    struct { const char *path; int *dst; } reads[] = {
        { "/sys/devices/system/cpu/intel_pstate/min_perf_pct",
          &out->min_perf_pct },
        { "/sys/devices/system/cpu/intel_pstate/max_perf_pct",
          &out->max_perf_pct },
        { "/sys/devices/system/cpu/intel_pstate/no_turbo",
          &out->no_turbo },
    };
    for (size_t i = 0; i < sizeof reads / sizeof reads[0]; i++) {
        FILE *sf = fopen(reads[i].path, "r");
        if (!sf) continue;
        char buf[32] = { 0 };
        if (fgets(buf, sizeof buf, sf)) *reads[i].dst = atoi(trim(buf));
        fclose(sf);
    }
}

/* Corre argv capturando stdout+stderr. pw != NULL: se escribe en
 * stdin (sudo -S). Devuelve exit code, -1 si fallo de exec. */
static int run_capture(char *const *argv, const char *pw, char *out,
                       size_t outsz)
{
    int outpipe[2] = { -1, -1 };
    int inpipe[2] = { -1, -1 };
    if (pipe(outpipe) != 0) return -1;
    if (pw && pipe(inpipe) != 0) {
        close(outpipe[0]);
        close(outpipe[1]);
        return -1;
    }
    pid_t pid = fork();
    if (pid < 0) {
        close(outpipe[0]);
        close(outpipe[1]);
        if (pw) {
            close(inpipe[0]);
            close(inpipe[1]);
        }
        return -1;
    }
    if (pid == 0) {
        dup2(outpipe[1], STDOUT_FILENO);
        dup2(outpipe[1], STDERR_FILENO);
        close(outpipe[0]);
        close(outpipe[1]);
        if (pw) {
            dup2(inpipe[0], STDIN_FILENO);
            close(inpipe[0]);
            close(inpipe[1]);
        }
        execv("/usr/bin/sudo", argv);
        _exit(127);
    }
    close(outpipe[1]);
    if (pw) {
        close(inpipe[0]);
        size_t pl = strlen(pw);
        if (pl > 0) {
            ssize_t wr = write(inpipe[1], pw, pl);
            (void)wr;
        }
        ssize_t wr = write(inpipe[1], "\n", 1);
        (void)wr;
        close(inpipe[1]);
    }
    if (out && outsz) {
        out[0] = '\0';
        size_t got = 0;
        char buf[512];
        ssize_t n;
        while ((n = read(outpipe[0], buf, sizeof buf)) > 0) {
            if (got < outsz - 1) {
                size_t take = (size_t)n < outsz - 1 - got
                                  ? (size_t)n
                                  : outsz - 1 - got;
                memcpy(out + got, buf, take);
                got += take;
            }
        }
        out[got] = '\0';
    } else {
        char buf[512];
        while (read(outpipe[0], buf, sizeof buf) > 0) {
        }
    }
    close(outpipe[0]);
    int st = 0;
    waitpid(pid, &st, 0);
    if (WIFEXITED(st)) return WEXITSTATUS(st);
    return -1;
}

int lane_power_apply(const lane_power_cfg *cfg, const char *id,
                     const char *pw, char *out, size_t outsz)
{
    const lane_power_mode *m = lane_power_find(cfg, id);
    if (!m) {
        snprintf(out, outsz, "modo desconocido: %s", id ? id : "(null)");
        return -1;
    }
    if (out && outsz) out[0] = '\0';

    if (pw && *pw) {
        char *argv[] = { "sudo", "-S", "-v", NULL };
        int rc = run_capture(argv, pw, NULL, 0);
        if (rc != 0) {
            snprintf(out, outsz, "contrasena incorrecta");
            return -1;
        }
    }

    char *argv[16];
    int argc = 0;
    argv[argc++] = "sudo";
    argv[argc++] = "-n";
    argv[argc++] = (char *)HELPER_PATH;
    char minbuf[16], maxbuf[16], ntbuf[16];
    if (m->governor && *m->governor) {
        argv[argc++] = "--governor";
        argv[argc++] = m->governor;
    }
    if (m->min_perf_pct >= 0) {
        snprintf(minbuf, sizeof minbuf, "%d", m->min_perf_pct);
        argv[argc++] = "--min-perf";
        argv[argc++] = minbuf;
    }
    if (m->max_perf_pct >= 0) {
        snprintf(maxbuf, sizeof maxbuf, "%d", m->max_perf_pct);
        argv[argc++] = "--max-perf";
        argv[argc++] = maxbuf;
    }
    if (m->no_turbo >= 0) {
        snprintf(ntbuf, sizeof ntbuf, "%d", m->no_turbo);
        argv[argc++] = "--no-turbo";
        argv[argc++] = ntbuf;
    }
    if (m->script && *m->script) {
        argv[argc++] = "--script";
        argv[argc++] = m->script;
    }
    argv[argc] = NULL;
    LANE_LOGI("power", "aplicando %s (%d args)", id, argc - 3);
    int rc = run_capture(argv, NULL, out, outsz);
    if (rc != 0 && out && outsz && !out[0])
        snprintf(out, outsz, "rc=%d", rc);
    return rc == 0 ? 0 : -1;
}

int lane_power_helper_installed(void)
{
    return lane_fs_exists(HELPER_PATH);
}
