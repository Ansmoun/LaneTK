/* data.c: samplers de datos del sistema (data en Lua).
 * Lecturas de /proc y /sys fail-soft; shell solo donde el Lua la
 * usaba (popen para comandos rapidos, system(&) para background). */

#include "lane/data.h"
#include "lane/util.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* ── helpers internos ────────────────────────────────────────────── */

/* Lee un archivo, recorta y devuelve malloc'd (NULL si no existe). */
static char *read_trimmed(const char *path)
{
    char *v = lane_util_read_file(path, 0);
    if (!v) return NULL;
    return lane_util_trim(v);
}

/* Primer numero del archivo, o fallback. */
static long long read_num_file(const char *path, long long fallback)
{
    char *v = read_trimmed(path);
    if (!v || !*v) {
        free(v);
        return fallback;
    }
    long long n = strtoll(v, NULL, 10);
    free(v);
    return n;
}

static double read_dbl_file(const char *path, double fallback)
{
    char *v = read_trimmed(path);
    if (!v || !*v) {
        free(v);
        return fallback;
    }
    double d = strtod(v, NULL);
    free(v);
    return d;
}

/* Primera linea del contenido, copiada a out (truncada si hace falta). */
static void first_line(const char *content, char *out, size_t cap)
{
    if (!out || !cap) return;
    out[0] = '\0';
    if (!content) return;
    const char *nl = strchr(content, '\n');
    size_t n = nl ? (size_t)(nl - content) : strlen(content);
    if (n >= cap) n = cap - 1;
    memcpy(out, content, n);
    out[n] = '\0';
}

static long long read_num_file_p(const char *base, const char *file,
                                 long long fallback)
{
    char path[192];
    snprintf(path, sizeof path, "%s/%s", base, file);
    return read_num_file(path, fallback);
}

/* Colapsa espacios repetidos a uno y recorta (in place). */
static void squeeze_spaces(char *s)
{
    char *w = s;
    for (char *r = s; *r; r++) {
        if (isspace((unsigned char)*r)) {
            while (r[1] && isspace((unsigned char)r[1])) r++;
            *w++ = ' ';
        } else {
            *w++ = *r;
        }
    }
    while (w > s && w[-1] == ' ') w--;
    *w = '\0';
}

/* ── cpu ─────────────────────────────────────────────────────────── */

typedef struct {
    long long active, idle;
} cpu_field;

#define CPU_MAX_ENTRIES (LANE_DATA_MAX_CORES + 1)

typedef struct {
    char name[16];
    cpu_field f;
} cpu_entry;

static int read_stat(cpu_entry *out, int max)
{
    char *txt = lane_util_read_file("/proc/stat", 0);
    if (!txt) return 0;
    int n = 0;
    char *line = txt;
    while (*line && n < max) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        char name[16];
        if (sscanf(line, "%15s", name) == 1 &&
            strncmp(name, "cpu", 3) == 0) {
            long long v[10] = { 0 };
            int nv = 0;
            char *p = line + strlen(name);
            char *endp;
            while (nv < 10) {
                long long x = strtoll(p, &endp, 10);
                if (endp == p) break;
                v[nv++] = x;
                p = endp;
            }
            cpu_field f;
            f.active = v[0] + v[1] + v[2] + v[5] + v[6] + v[7];
            f.idle = v[3] + v[4];
            snprintf(out[n].name, sizeof out[n].name, "%s", name);
            out[n].f = f;
            n++;
        }
        if (!nl) break;
        line = nl + 1;
    }
    free(txt);
    return n;
}

/* Estado previo para el delta (persistente entre samples). */
static cpu_entry prev_stat[CPU_MAX_ENTRIES];
static int prev_n = 0;
static int have_prev = 0;

void lane_data_cpu_reset(void)
{
    have_prev = 0;
}

lane_data_cpu lane_data_cpu_sample(void)
{
    lane_data_cpu c;
    memset(&c, 0, sizeof c);
    c.temp_c = -1;

    cpu_entry cur[CPU_MAX_ENTRIES];
    int n = read_stat(cur, CPU_MAX_ENTRIES);

    for (int i = 0; i < n; i++) {
        if (strcmp(cur[i].name, "cpu") == 0) continue;
        if (c.n_cores < LANE_DATA_MAX_CORES) c.n_cores++;
    }

    if (have_prev) {
        for (int i = 0; i < n; i++) {
            cpu_field *p = NULL;
            for (int j = 0; j < prev_n; j++) {
                if (strcmp(prev_stat[j].name, cur[i].name) == 0) {
                    p = &prev_stat[j].f;
                    break;
                }
            }
            if (!p) continue;
            long long da = cur[i].f.active - p->active;
            long long di = cur[i].f.idle - p->idle;
            long long tot = da + di;
            if (tot <= 0) continue;
            double u = (double)da / (double)tot;
            if (strcmp(cur[i].name, "cpu") == 0) {
                c.usage = u;
            } else {
                int idx = atoi(cur[i].name + 3);
                if (idx >= 0 && idx < LANE_DATA_MAX_CORES)
                    c.per_core[idx] = u;
            }
        }
    }
    memcpy(prev_stat, cur, sizeof(cur[0]) * (size_t)n);
    prev_n = n;
    have_prev = 1;

    c.freq_mhz = read_num_file(
        "/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", 0) / 1000.0;

    const char *ct = lane_data_temps_find_coretemp();
    if (ct) {
        char path[192], label[64];
        for (int i = 1; i <= 20; i++) {
            snprintf(path, sizeof path, "%s/temp%d_label", ct, i);
            char *l = read_trimmed(path);
            if (!l) continue;
            snprintf(label, sizeof label, "%s", l);
            free(l);
            if (strcmp(label, "Package id 0") == 0 ||
                strcmp(label, "Core 0") == 0) {
                snprintf(path, sizeof path, "%s/temp%d_input", ct, i);
                char *v = read_trimmed(path);
                if (v) {
                    c.temp_c = (int)(strtod(v, NULL) / 1000.0);
                    free(v);
                }
                break;
            }
        }
    }
    return c;
}

lane_data_cpu_info lane_data_cpu_info_read(void)
{
    lane_data_cpu_info info;
    memset(&info, 0, sizeof info);
    snprintf(info.model, sizeof info.model, "?");
    snprintf(info.loadavg, sizeof info.loadavg, "?");

    char *ci = lane_util_read_file("/proc/cpuinfo", 0);
    if (ci) {
        char *p = strstr(ci, "model name");
        if (p) {
            p = strchr(p, ':');
            if (p) {
                p++;
                char tmp[192];
                const char *nl = strchr(p, '\n');
                size_t n = nl ? (size_t)(nl - p) : strlen(p);
                if (n >= sizeof tmp) n = sizeof tmp - 1;
                memcpy(tmp, p, n);
                tmp[n] = '\0';
                char *w = tmp;
                for (char *r = tmp; *r; r++) {
                    if (*r == '(' && (r[1] == 'R' || r[1] == 'T') &&
                        r[2] == ')' )
                        r += 2;
                    else
                        *w++ = *r;
                }
                *w = '\0';
                squeeze_spaces(tmp);
                snprintf(info.model, sizeof info.model, "%.127s", tmp);
            }
        }
        free(ci);
    }

    char *up = lane_util_read_file("/proc/uptime", 0);
    if (up) {
        info.uptime_s = strtod(up, NULL);
        free(up);
    }

    char *la = lane_util_read_file("/proc/loadavg", 0);
    if (la) {
        char tmp[32];
        first_line(la, tmp, sizeof tmp);
        char *sp = strchr(tmp, ' ');
        if (sp) *sp = '\0';
        snprintf(info.loadavg, sizeof info.loadavg, "%s", tmp);
        free(la);
    }
    return info;
}

lane_data_freq_range lane_data_cpu_freq_range(void)
{
    lane_data_freq_range r;
    long long mn = read_num_file(
        "/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_min_freq", 0);
    long long mx = read_num_file(
        "/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq", 0);
    r.min = mn > 0 ? (int)(mn / 1000) : 800;
    r.max = mx > 0 ? (int)(mx / 1000) : 1100;
    return r;
}

/* ── ram ─────────────────────────────────────────────────────────── */

static long meminfo_val(const char *mi, const char *key)
{
    char pat[32];
    snprintf(pat, sizeof pat, "%s:", key);
    char *p = strstr(mi, pat);
    if (!p) return 0;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t') p++;
    return strtol(p, NULL, 10);
}

lane_data_ram lane_data_ram_sample(void)
{
    lane_data_ram r;
    memset(&r, 0, sizeof r);

    char *mi = lane_util_read_file("/proc/meminfo", 0);
    if (!mi) return r;
    r.total = meminfo_val(mi, "MemTotal");
    r.free_kb = meminfo_val(mi, "MemFree");
    r.buffers = meminfo_val(mi, "Buffers");
    r.cached = meminfo_val(mi, "Cached");
    r.srecl = meminfo_val(mi, "SReclaimable");
    r.shmem = meminfo_val(mi, "Shmem");
    r.avail = meminfo_val(mi, "MemAvailable");
    free(mi);

    if (r.avail == 0)
        r.avail = r.free_kb + r.buffers + r.cached;

    long used = r.total - r.free_kb - r.buffers - r.cached - r.srecl +
                r.shmem;
    r.used = used > 0 ? used : 0;
    r.pct = r.total > 0 ? (double)r.used / (double)r.total : 0.0;

    char *sw = lane_util_read_file("/proc/swaps", 0);
    if (sw) {
        char *nl = strchr(sw, '\n');
        if (nl) {
            long st = 0, su = 0;
            char path[128], type[32];
            if (sscanf(nl + 1, "%127s %31s %ld %ld", path, type, &st,
                       &su) >= 4) {
                r.swap_total = st;
                r.swap_used = su;
            }
        }
        free(sw);
    }
    r.swap_pct = r.swap_total > 0
        ? (double)r.swap_used / (double)r.swap_total : 0.0;
    return r;
}

int lane_data_ram_swappiness(void)
{
    char *v = read_trimmed("/proc/sys/vm/swappiness");
    if (!v) return 60;
    int n = atoi(v);
    free(v);
    return n > 0 ? n : 60;
}

int lane_data_ram_set_swappiness(int v)
{
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    char cmd[96];
    snprintf(cmd, sizeof cmd,
             "sudo -n sysctl -w vm.swappiness=%d >/dev/null 2>&1 &", v);
    int rc = system(cmd);
    (void)rc;
    return v;
}

int lane_data_ram_modules(lane_data_ram_mod *mods, int max)
{
    char *out = lane_util_shell_once(
        "sudo -n /usr/bin/dmidecode -t memory 2>/dev/null");
    if (!out || strlen(out) < 50) {
        free(out);
        out = lane_util_shell_once(
            "sudo -n /usr/sbin/dmidecode -t memory 2>/dev/null");
    }
    if (!out || strlen(out) < 50) {
        free(out);
        return -1;
    }

    int n = 0;
    char *p = out;
    while (n < max && (p = strstr(p, "Memory Device\n")) != NULL) {
        p += strlen("Memory Device\n");
        char *end = strstr(p, "\n\n");
        size_t len = end ? (size_t)(end - p) : strlen(p);
        char block[1024];
        if (len >= sizeof block) len = sizeof block - 1;
        memcpy(block, p, len);
        block[len] = '\0';
        p += len;

        char size[64] = "", type[64] = "", speed[64] = "";
        char manuf[64] = "", part[64] = "";
        char *line = block;
        while (line && *line) {
            char *nl = strchr(line, '\n');
            if (nl) *nl = '\0';
            char *val = strchr(line, ':');
            if (val) {
                val++;
                while (*val == ' ') val++;
                if (strncmp(line, "Size:", 5) == 0)
                    snprintf(size, sizeof size, "%s", val);
                else if (strncmp(line, "Type:", 5) == 0)
                    snprintf(type, sizeof type, "%s", val);
                else if (strncmp(line, "Speed:", 6) == 0)
                    snprintf(speed, sizeof speed, "%s", val);
                else if (strncmp(line, "Manufacturer:", 13) == 0)
                    snprintf(manuf, sizeof manuf, "%s", val);
                else if (strncmp(line, "Part Number:", 12) == 0)
                    snprintf(part, sizeof part, "%s", val);
            }
            line = nl ? nl + 1 : NULL;
        }
        if (size[0] == '\0' || strstr(size, "No Module Installed") ||
            size[0] == '0' || strstr(size, "Unknown"))
            continue;

        snprintf(mods[n].size, sizeof mods[n].size, "%.31s", size);
        snprintf(mods[n].type, sizeof mods[n].type, "%.31s",
                 type[0] ? type : "?");
        snprintf(mods[n].speed, sizeof mods[n].speed, "%.31s",
                 speed[0] ? speed : "?");
        snprintf(mods[n].manuf, sizeof mods[n].manuf, "%.63s",
                 manuf[0] ? manuf : "?");
        snprintf(mods[n].part, sizeof mods[n].part, "%.63s",
                 part[0] ? part : "?");
        n++;
    }
    free(out);
    return n;
}

/* ── net ─────────────────────────────────────────────────────────── */

static const char *traffic_dir(void)
{
    static char dir[256];
    if (!dir[0]) {
        const char *home = getenv("HOME");
        snprintf(dir, sizeof dir, "%s/.local/share/lane/traffic",
                 home ? home : "/tmp");
    }
    return dir;
}

static int add_by_net(lane_data_net_traffic *t, const char *iface,
                      long long rx, long long tx)
{
    for (int i = 0; i < t->n_ifaces; i++) {
        if (strcmp(t->by_net[i].iface, iface) == 0) {
            t->by_net[i].rx += rx;
            t->by_net[i].tx += tx;
            return 0;
        }
    }
    if (t->n_ifaces >= 16) return -1;
    snprintf(t->by_net[t->n_ifaces].iface,
             sizeof t->by_net[0].iface, "%s", iface);
    t->by_net[t->n_ifaces].rx = rx;
    t->by_net[t->n_ifaces].tx = tx;
    t->n_ifaces++;
    return 0;
}

lane_data_net_traffic lane_data_net_traffic_days(int days)
{
    lane_data_net_traffic total;
    memset(&total, 0, sizeof total);

    time_t now = time(NULL);
    for (int i = 0; i < days; i++) {
        char day[32], path[320];
        time_t t = now - (time_t)i * 86400;
        struct tm tmv;
        localtime_r(&t, &tmv);
        strftime(day, sizeof day, "%Y-%m-%d", &tmv);
        snprintf(path, sizeof path, "%s/%s.tsv", traffic_dir(), day);

        char *content = lane_util_read_file(path, 0);
        if (!content) continue;
        for (char *line = strtok(content, "\n"); line;
             line = strtok(NULL, "\n")) {
            char ts[64], iface[64], ssid[64];
            long long rx = 0, tx = 0;
            if (sscanf(line, "%63[^|]|%63[^|]|%63[^|]|%lld|%lld",
                       ts, iface, ssid, &rx, &tx) != 5)
                continue;
            total.rx += rx;
            total.tx += tx;
            add_by_net(&total, iface, rx, tx);
        }
        free(content);
    }
    return total;
}

void lane_data_net_summary_read(lane_data_net_summary *out)
{
    static lane_data_net_summary cache;
    static time_t cache_time = 0;
    time_t now = time(NULL);
    if (cache_time == 0 || now - cache_time >= 30) {
        memset(&cache, 0, sizeof cache);
        cache.hoy = lane_data_net_traffic_days(1);
        cache.semana = lane_data_net_traffic_days(7);
        cache.mes = lane_data_net_traffic_days(30);
        cache_time = now;
    }
    *out = cache;
}

lane_data_net_iface_info lane_data_net_iface_info_read(const char *iface)
{
    lane_data_net_iface_info res;
    memset(&res, 0, sizeof res);
    snprintf(res.iface, sizeof res.iface, "%s",
             iface ? iface : "");
    snprintf(res.tipo, sizeof res.tipo, "-");
    snprintf(res.ip, sizeof res.ip, "-");
    snprintf(res.gw, sizeof res.gw, "-");
    snprintf(res.ssid, sizeof res.ssid, "-");
    if (!iface || !*iface) return res;

    if (strncmp(iface, "wl", 2) == 0 || strncmp(iface, "wlan", 4) == 0)
        snprintf(res.tipo, sizeof res.tipo, "WiFi");
    else if (strncmp(iface, "en", 2) == 0 ||
             strncmp(iface, "eth", 3) == 0)
        snprintf(res.tipo, sizeof res.tipo, "Ethernet");
    else
        snprintf(res.tipo, sizeof res.tipo, "Otro");

    char cmd[256];
    snprintf(cmd, sizeof cmd,
             "ip -4 addr show %s 2>/dev/null | "
             "awk '/inet / {print $2; exit}'",
             iface);
    char *ip = lane_util_shell_once(cmd);
    if (ip) {
        char *tip = lane_util_trim(ip);
        char *slash = strchr(tip, '/');
        if (slash) *slash = '\0';
        if (*tip) snprintf(res.ip, sizeof res.ip, "%s", tip);
        free(ip);
    }

    char *gw = lane_util_shell_once(
        "ip route show default 2>/dev/null | awk '{print $3; exit}'");
    if (gw) {
        char *tg = lane_util_trim(gw);
        if (*tg) snprintf(res.gw, sizeof res.gw, "%s", tg);
        free(gw);
    }

    char *ssid = lane_util_shell_once("iwgetid -r 2>/dev/null");
    if (ssid) {
        char *ts = lane_util_trim(ssid);
        if (*ts) snprintf(res.ssid, sizeof res.ssid, "%s", ts);
        free(ssid);
    }
    return res;
}

int lane_data_net_iface_bytes(const char *iface, long long *rx,
                              long long *tx)
{
    if (!iface || !*iface) return 0;
    char path[160];
    snprintf(path, sizeof path, "/sys/class/net/%s/statistics/rx_bytes",
             iface);
    *rx = read_num_file(path, 0);
    snprintf(path, sizeof path, "/sys/class/net/%s/statistics/tx_bytes",
             iface);
    *tx = read_num_file(path, 0);
    return 1;
}

/* ── bateria ─────────────────────────────────────────────────────── */

static const char *bat_base(void)
{
    static char base[320];
    static int found = 0;
    if (!found) {
        found = 1;
        base[0] = '\0';
        DIR *d = opendir("/sys/class/power_supply");
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                if (strncmp(e->d_name, "BAT", 3) == 0) {
                    snprintf(base, sizeof base,
                             "/sys/class/power_supply/%s", e->d_name);
                    break;
                }
            }
            closedir(d);
        }
    }
    return base;
}

int lane_data_bat_available(void)
{
    return bat_base()[0] != '\0';
}

static char *bat_str(const char *base, const char *file)
{
    char path[192];
    snprintf(path, sizeof path, "%s/%s", base, file);
    return read_trimmed(path);
}

int lane_data_bat_sample(lane_data_bat *out)
{
    const char *base = bat_base();
    if (!*base) return 0;
    lane_data_bat *st = out;
    memset(st, 0, sizeof *st);
    snprintf(st->base, sizeof st->base, "%.127s", base);

    char *s;
    if ((s = bat_str(base, "status"))) {
        snprintf(st->status, sizeof st->status, "%.31s", s);
        free(s);
    } else {
        snprintf(st->status, sizeof st->status, "N/A");
    }
    if ((s = bat_str(base, "capacity_level"))) {
        snprintf(st->capacity_level, sizeof st->capacity_level, "%.31s", s);
        free(s);
    } else {
        snprintf(st->capacity_level, sizeof st->capacity_level, "-");
    }
    if ((s = bat_str(base, "technology"))) {
        snprintf(st->technology, sizeof st->technology, "%.31s", s);
        free(s);
    } else {
        snprintf(st->technology, sizeof st->technology, "?");
    }
    if ((s = bat_str(base, "model_name"))) {
        snprintf(st->model, sizeof st->model, "%.63s", s);
        free(s);
    } else {
        snprintf(st->model, sizeof st->model, "?");
    }
    if ((s = bat_str(base, "manufacturer"))) {
        snprintf(st->vendor, sizeof st->vendor, "%.63s", s);
        free(s);
    } else {
        snprintf(st->vendor, sizeof st->vendor, "?");
    }
    if ((s = bat_str(base, "serial_number"))) {
        snprintf(st->serial, sizeof st->serial, "%.63s", s);
        free(s);
    } else {
        snprintf(st->serial, sizeof st->serial, "?");
    }
    st->capacity = (int)read_num_file_p(base, "capacity", 0);

    long long cyc = read_num_file_p(base, "cycle_count", -1);
    st->cycle_count = (int)cyc;

    double t_raw = -1;
    char tpath[192];
    snprintf(tpath, sizeof tpath, "%s/temp", base);
    t_raw = read_dbl_file(tpath, -1);
    if (t_raw < 0) {
        snprintf(tpath, sizeof tpath, "%s/temp_now", base);
        t_raw = read_dbl_file(tpath, -1);
    }
    if (t_raw > 0) {
        st->has_temp = 1;
        st->temp_c = t_raw > 1000 ? t_raw / 100.0 : t_raw / 10.0;
    }

    st->charge_now = read_num_file_p(base, "charge_now", 0);
    st->charge_full = read_num_file_p(base, "charge_full", 0);
    st->charge_full_design =
        read_num_file_p(base, "charge_full_design", 0);
    st->current_now = read_num_file_p(base, "current_now", 0);
    st->voltage_now = read_num_file_p(base, "voltage_now", 0);
    st->voltage_min_design =
        read_num_file_p(base, "voltage_min_design", 0);

    snprintf(tpath, sizeof tpath, "%s/power", base);
    double pw = read_dbl_file(tpath, -1);
    if (pw >= 0)
        st->power_w = pw / 1000000.0;
    else
        st->power_w = ((double)st->current_now *
                       (double)st->voltage_now) / 1e12;

    if (st->charge_full_design > 0)
        st->charge_full_pct = (int)((double)st->charge_full /
            (double)st->charge_full_design * 100.0 + 0.5);

    if (st->current_now > 0) {
        if (strcmp(st->status, "Discharging") == 0)
            st->time_hours = (double)st->charge_now /
                             (double)st->current_now;
        else if (strcmp(st->status, "Charging") == 0)
            st->time_hours = (double)(st->charge_full - st->charge_now) /
                             (double)st->current_now;
        if (st->time_hours < 0) st->time_hours = 0;
    }
    return 1;
}

/* ── brillo ──────────────────────────────────────────────────────── */

static const char *blight_base(void)
{
    static char base[320];
    static int found = 0;
    if (!found) {
        found = 1;
        base[0] = '\0';
        DIR *d = opendir("/sys/class/backlight");
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                if (e->d_name[0] == '.') continue;
                snprintf(base, sizeof base, "/sys/class/backlight/%s",
                         e->d_name);
                break;
            }
            closedir(d);
        }
    }
    return base;
}

int lane_data_brightness_available(void)
{
    return blight_base()[0] != '\0';
}

int lane_data_brightness_sample(double *pct, long *cur, long *max)
{
    const char *b = blight_base();
    if (!*b) return 0;
    char path[160];
    snprintf(path, sizeof path, "%s/brightness", b);
    long c = (long)read_num_file(path, 0);
    snprintf(path, sizeof path, "%s/max_brightness", b);
    long m = (long)read_num_file(path, 0);
    if (m <= 0) return 0;
    if (cur) *cur = c;
    if (max) *max = m;
    if (pct) *pct = (double)c / (double)m;
    return 1;
}

void lane_data_brightness_set(int pct)
{
    const char *b = blight_base();
    if (!*b) return;
    if (pct < 1) pct = 1;
    if (pct > 100) pct = 100;
    const char *dev = strrchr(b, '/');
    dev = dev ? dev + 1 : b;

    char cmd[256];
    snprintf(cmd, sizeof cmd, "command -v brightnessctl 2>/dev/null");
    char *ctl = lane_util_shell_once(cmd);
    int has_ctl = ctl && *ctl;
    free(ctl);

    if (has_ctl) {
        snprintf(cmd, sizeof cmd,
                 "brightnessctl -d %s set %d%% >/dev/null 2>&1", dev, pct);
    } else {
        char path[160];
        snprintf(path, sizeof path, "%s/max_brightness", b);
        long max = (long)read_num_file(path, 0);
        if (max <= 0) return;
        snprintf(cmd, sizeof cmd,
                 "sh -c 'echo %ld > %s/brightness' 2>/dev/null",
                 max * pct / 100, b);
    }
    int rc = system(cmd);
    (void)rc;
}

/* ── disco ───────────────────────────────────────────────────────── */

int lane_data_disk_partitions(lane_data_part *parts, int max)
{
    char *out = lane_util_shell_once("LC_ALL=C df -hP 2>/dev/null");
    if (!out) return 0;

    int n = 0;
    for (char *line = strtok(out, "\n"); line; line = strtok(NULL, "\n")) {
        char fs[64], size[32], used[32], avail[32], mount[128];
        int pct = 0;
        if (sscanf(line, "%63s %31s %31s %31s %d%% %127s", fs, size,
                   used, avail, &pct, mount) != 6)
            continue;
        if (mount[0] != '/') continue;

        int skip = 0;
        const char *bad_fs[] = { "tmpfs", "devtmpfs", "udev",
                                 "squashfs", "efivarfs" };
        for (size_t i = 0; i < sizeof bad_fs / sizeof bad_fs[0]; i++) {
            if (strstr(fs, bad_fs[i])) {
                skip = 1;
                break;
            }
        }
        const char *bad_mnt[] = { "/run", "/sys", "/proc", "/dev",
                                  "/media" };
        for (size_t i = 0; i < sizeof bad_mnt / sizeof bad_mnt[0]; i++) {
            size_t l = strlen(bad_mnt[i]);
            if (strncmp(mount, bad_mnt[i], l) == 0 &&
                (mount[l] == '\0' || mount[l] == '/')) {
                skip = 1;
                break;
            }
        }
        if (skip) continue;
        if (n >= max) break;

        lane_data_part *d = &parts[n++];
        memset(d, 0, sizeof *d);
        snprintf(d->dev, sizeof d->dev, "%.63s", fs);
        snprintf(d->size, sizeof d->size, "%.15s", size);
        snprintf(d->used, sizeof d->used, "%.15s", used);
        snprintf(d->avail, sizeof d->avail, "%.15s", avail);
        d->pct = pct;
        snprintf(d->mount, sizeof d->mount, "%.127s", mount);
    }
    free(out);

    /* orden por mount */
    for (int i = 1; i < n; i++) {
        lane_data_part tmp = parts[i];
        int j = i - 1;
        while (j >= 0 && strcmp(parts[j].mount, tmp.mount) > 0) {
            parts[j + 1] = parts[j];
            j--;
        }
        parts[j + 1] = tmp;
    }

    /* enriquecer con lsblk -P */
    char *lb = lane_util_shell_once(
        "lsblk -P -o NAME,LABEL,FSTYPE,MOUNTPOINT 2>/dev/null");
    if (lb) {
        for (char *line = strtok(lb, "\n"); line;
             line = strtok(NULL, "\n")) {
            char name[64] = "", label[64] = "", fstype[32] = "";
            char mnt[128] = "";
            char *p;
            if ((p = strstr(line, "NAME=\""))) {
                p += 6;
                char *q = strchr(p, '"');
                if (q && (size_t)(q - p) < sizeof name) {
                    memcpy(name, p, (size_t)(q - p));
                    name[q - p] = '\0';
                }
            }
            if ((p = strstr(line, "LABEL=\""))) {
                p += 7;
                char *q = strchr(p, '"');
                if (q && (size_t)(q - p) < sizeof label) {
                    memcpy(label, p, (size_t)(q - p));
                    label[q - p] = '\0';
                }
            }
            if ((p = strstr(line, "FSTYPE=\""))) {
                p += 8;
                char *q = strchr(p, '"');
                if (q && (size_t)(q - p) < sizeof fstype) {
                    memcpy(fstype, p, (size_t)(q - p));
                    fstype[q - p] = '\0';
                }
            }
            if ((p = strstr(line, "MOUNTPOINT=\""))) {
                p += 12;
                char *q = strchr(p, '"');
                if (q && (size_t)(q - p) < sizeof mnt) {
                    memcpy(mnt, p, (size_t)(q - p));
                    mnt[q - p] = '\0';
                }
            }
            if (!mnt[0] || !name[0]) continue;
            for (int i = 0; i < n; i++) {
                if (strcmp(parts[i].mount, mnt) == 0) {
                    if (fstype[0])
                        snprintf(parts[i].fs_type,
                                 sizeof parts[i].fs_type, "%.31s", fstype);
                    snprintf(parts[i].label, sizeof parts[i].label,
                             "%.63s", label);
                    snprintf(parts[i].dev, sizeof parts[i].dev,
                             "/dev/%.57s", name);
                    break;
                }
            }
        }
        free(lb);
    }
    return n;
}

int lane_data_disk_smart_read(lane_data_smart *out)
{
    char *content = lane_util_read_file("/tmp/lanetk-smart.tsv", 0);
    if (!content || !*content) {
        free(content);
        return 0;
    }
    char line[1024];
    first_line(content, line, sizeof line);
    free(content);

    char *f[24];
    int nf = 0;
    char *p = line;
    while (nf < 24) {
        f[nf++] = p;
        char *tab = strchr(p, '\t');
        if (!tab) break;
        *tab = '\0';
        p = tab + 1;
    }
    if (nf < 22) return 0;

    memset(out, 0, sizeof *out);
    out->passed = strcmp(f[0], "true") == 0;
    out->temp = strtod(f[1], NULL);
    out->hours = strtol(f[2], NULL, 10);
    out->cycles = strtol(f[3], NULL, 10);
    out->realloc_bad = strtol(f[4], NULL, 10);
    out->pending = strtol(f[5], NULL, 10);
    out->offline = strtol(f[6], NULL, 10);
    out->crc = strtol(f[7], NULL, 10);
    out->load_cycles = strtol(f[8], NULL, 10);
    out->lba_written = strtoll(f[9], NULL, 10);
    out->lba_read = strtoll(f[10], NULL, 10);
    snprintf(out->model_family, sizeof out->model_family, "%s",
             f[11][0] ? f[11] : "?");
    snprintf(out->model_name, sizeof out->model_name, "%s",
             f[12][0] ? f[12] : "?");
    snprintf(out->serial, sizeof out->serial, "%s",
             f[13][0] ? f[13] : "?");
    snprintf(out->firmware, sizeof out->firmware, "%s",
             f[14][0] ? f[14] : "?");
    out->cap_bytes = strtoll(f[15], NULL, 10);
    out->rotation = atoi(f[16]);
    snprintf(out->form_factor, sizeof out->form_factor, "%s",
             f[17][0] ? f[17] : "?");
    out->sec_logical = atoi(f[18]);
    out->sec_physical = atoi(f[19]);
    snprintf(out->sata_version, sizeof out->sata_version, "%s",
             f[20][0] ? f[20] : "?");
    snprintf(out->sata_link, sizeof out->sata_link, "%s",
             f[21][0] ? f[21] : "?");
    return 1;
}

void lane_data_disk_smart_trigger(const char *device)
{
    const char *dev = device ? device : "/dev/sda";
    const char *jq =
        "[ .smart_status.passed,"
        " (.temperature.current // 0),"
        " (.power_on_time.hours // 0),"
        " (.power_cycle_count // 0),"
        " ((.ata_smart_attributes.table[] | select(.id==5)   | .raw.value) // 0),"
        " ((.ata_smart_attributes.table[] | select(.id==197) | .raw.value) // 0),"
        " ((.ata_smart_attributes.table[] | select(.id==198) | .raw.value) // 0),"
        " ((.ata_smart_attributes.table[] | select(.id==199) | .raw.value) // 0),"
        " ((.ata_smart_attributes.table[] | select(.id==193) | .raw.value) // 0),"
        " ((.ata_smart_attributes.table[] | select(.id==241) | .raw.value) // 0),"
        " ((.ata_smart_attributes.table[] | select(.id==242) | .raw.value) // 0),"
        " (.model_family    // \"?\"),"
        " (.model_name      // \"?\"),"
        " (.serial_number   // \"?\"),"
        " (.firmware_version// \"?\"),"
        " (.user_capacity.bytes // 0),"
        " (.rotation_rate   // 0),"
        " (.form_factor.name // \"?\"),"
        " (.sector_size.logical  // 0),"
        " (.sector_size.physical // 0),"
        " (.sata_version.string  // \"?\"),"
        " (.interface_speed.current.string // \"?\")"
        " ] | @tsv";
    char tmp[64], cmd[1600];
    snprintf(tmp, sizeof tmp, "%s.tmp", "/tmp/lanetk-smart.tsv");
    snprintf(cmd, sizeof cmd,
             "(sudo -n /usr/bin/smartctl -j -a %s 2>/dev/null "
             "| jq -r '%s' > %s 2>/dev/null && mv %s %s) &",
             dev, jq, tmp, tmp, "/tmp/lanetk-smart.tsv");
    int rc = system(cmd);
    (void)rc;
}

/* ── gpu ─────────────────────────────────────────────────────────── */

int lane_data_gpu_status_read(lane_data_gpu_status *out)
{
    char *content = lane_util_read_file("/tmp/gpu-status.txt", 0);
    if (!content) return 0;
    char line[512];
    first_line(content, line, sizeof line);
    free(content);

    char *f[8] = { 0 };
    int nf = 0;
    char *p = line;
    while (nf < 8) {
        f[nf++] = p;
        char *bar = strchr(p, '|');
        if (!bar) break;
        *bar = '\0';
        p = bar + 1;
    }
    if (nf < 7) return 0;
    out->freq = strtod(f[0], NULL);
    out->rc6 = strtod(f[1], NULL);
    out->power = strtod(f[2], NULL);
    out->irqs = strtod(f[3], NULL);
    out->render = strtod(f[4], NULL);
    out->blitter = strtod(f[5], NULL);
    out->video = strtod(f[6], NULL);
    return 1;
}

lane_data_gpu_specs lane_data_gpu_specs_read(void)
{
    lane_data_gpu_specs s = { 350, 1000, 1000 };
    int v;
    v = (int)read_num_file("/sys/class/drm/card0/gt_min_freq_mhz", 0);
    if (v > 0) s.min = v;
    v = (int)read_num_file("/sys/class/drm/card0/gt_max_freq_mhz", 0);
    if (v > 0) s.max = v;
    v = (int)read_num_file("/sys/class/drm/card0/gt_boost_freq_mhz", 0);
    if (v > 0) s.boost = v;
    return s;
}

/* ── temperaturas ────────────────────────────────────────────────── */

const char *lane_data_temps_find_coretemp(void)
{
    static char found[64];
    static int searched = 0;
    if (!searched) {
        searched = 1;
        found[0] = '\0';
        DIR *d = opendir("/sys/class/hwmon");
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                if (strncmp(e->d_name, "hwmon", 5) != 0) continue;
                char path[96], name[64];
                snprintf(path, sizeof path, "/sys/class/hwmon/%.63s/name",
                         e->d_name);
                char *v = read_trimmed(path);
                if (!v) continue;
                snprintf(name, sizeof name, "%s", v);
                free(v);
                if (strcmp(name, "coretemp") == 0) {
                    snprintf(found, sizeof found, "/sys/class/hwmon/%.31s",
                             e->d_name);
                    break;
                }
            }
            closedir(d);
        }
    }
    return found[0] ? found : NULL;
}

lane_data_temps lane_data_temps_read(void)
{
    lane_data_temps t = { -1, -1, -1, -1, -1 };

    const char *ct = lane_data_temps_find_coretemp();
    if (ct) {
        char path[192], label[64];
        for (int i = 1; i <= 20; i++) {
            snprintf(path, sizeof path, "%s/temp%d_input", ct, i);
            char *v = read_trimmed(path);
            if (!v) continue;
            double val = strtod(v, NULL);
            free(v);
            snprintf(path, sizeof path, "%s/temp%d_label", ct, i);
            char *l = read_trimmed(path);
            if (!l) continue;
            snprintf(label, sizeof label, "%s", l);
            free(l);
            int temp = (int)(val / 1000.0);
            if (strcmp(label, "Core 0") == 0) t.core0 = temp;
            else if (strcmp(label, "Core 1") == 0) t.core1 = temp;
            else if (strcmp(label, "Package id 0") == 0) t.pkg = temp;
        }
    }

    double z0 = read_dbl_file(
        "/sys/class/thermal/thermal_zone0/temp", -1);
    double z1 = read_dbl_file(
        "/sys/class/thermal/thermal_zone1/temp", -1);
    if (z0 >= 0) t.board = (int)(z0 / 1000.0);
    if (z1 >= 0) t.x86 = (int)(z1 / 1000.0);
    return t;
}

int lane_data_temps_smart(double *out_c)
{
    char *v = read_trimmed("/tmp/disk-temp.txt");
    if (!v) return 0;
    *out_c = strtod(v, NULL);
    free(v);
    return 1;
}

/* ── wifi ────────────────────────────────────────────────────────── */

char *lane_data_wifi_iface(void)
{
    char *out = lane_util_shell_once(
        "ip route show default 2>/dev/null | awk '{print $5; exit}'");
    if (out) lane_util_trim(out);
    return out;
}

char *lane_data_wifi_ssid(void)
{
    char *out = lane_util_shell_once("iwgetid -r 2>/dev/null");
    if (out) lane_util_trim(out);
    return out;
}

void lane_data_wifi_signal_bars(double sig, char *out, size_t cap)
{
    int n = (int)(sig / 20.0 + 0.5);
    if (n > 5) n = 5;
    if (n < 0) n = 0;
    size_t used = 0;
    for (int i = 0; i < n && used + 4 < cap; i++) {
        used += (size_t)snprintf(out + used, cap - used, "%s", "▮");
    }
    for (int i = n; i < 5 && used + 4 < cap; i++) {
        used += (size_t)snprintf(out + used, cap - used, "%s", "▯");
    }
    snprintf(out + used, cap - used, "  %3d%%", (int)sig);
}

int lane_data_wifi_find_saved(const char *ssid)
{
    char *out = lane_util_shell_once(
        "nmcli -t -f NAME,TYPE connection show 2>/dev/null");
    if (!out) return 0;
    int found = 0;
    for (char *line = strtok(out, "\n"); line && !found;
         line = strtok(NULL, "\n")) {
        char *colon = strrchr(line, ':');
        if (!colon) continue;
        *colon = '\0';
        if (strcmp(line, ssid) == 0 &&
            strcmp(colon + 1, "802-11-wireless") == 0)
            found = 1;
    }
    free(out);
    return found;
}

/* ── volumen ─────────────────────────────────────────────────────── */

static lane_vol_backend vol_backend(void)
{
    static lane_vol_backend b = LANE_VOL_NONE;
    static int detected = 0;
    if (!detected) {
        detected = 1;
        char *w = lane_util_shell_once("command -v pactl 2>/dev/null");
        if (w && *w) b = LANE_VOL_PACTL;
        free(w);
        if (b == LANE_VOL_NONE) {
            w = lane_util_shell_once("command -v wpctl 2>/dev/null");
            if (w && *w) b = LANE_VOL_WPCTL;
            free(w);
        }
        if (b == LANE_VOL_NONE) {
            w = lane_util_shell_once("command -v amixer 2>/dev/null");
            if (w && *w) b = LANE_VOL_AMIXER;
            free(w);
        }
    }
    return b;
}

lane_vol_backend lane_data_volume_backend(void)
{
    return vol_backend();
}

int lane_data_volume_available(void)
{
    return vol_backend() != LANE_VOL_NONE;
}

int lane_data_volume_sample(double *pct, int *muted)
{
    lane_vol_backend b = vol_backend();
    if (b == LANE_VOL_NONE) return 0;

    if (b == LANE_VOL_PACTL) {
        char *out = lane_util_shell_once(
            "pactl get-sink-volume @DEFAULT_SINK@ 2>/dev/null");
        if (!out) return 0;
        char *line = out;
        char *nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        char *pc = strchr(line, '%');
        if (!pc) {
            free(out);
            return 0;
        }
        char *digits = pc;
        while (digits > line && isdigit((unsigned char)digits[-1]))
            digits--;
        double p = strtod(digits, NULL) / 100.0;
        free(out);
        int m = 0;
        char *mo = lane_util_shell_once(
            "pactl get-sink-mute @DEFAULT_SINK@ 2>/dev/null");
        if (mo) {
            m = strstr(mo, "yes") != NULL;
            free(mo);
        }
        *pct = p;
        *muted = m;
        return 1;
    }

    if (b == LANE_VOL_WPCTL) {
        char *out = lane_util_shell_once(
            "wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null");
        if (!out) return 0;
        char *v = strstr(out, "Volume:");
        if (!v) {
            free(out);
            return 0;
        }
        double p = strtod(v + 7, NULL);
        int m = strstr(out, "MUTED") != NULL;
        free(out);
        *pct = p;
        *muted = m;
        return 1;
    }
    return 0;
}

void lane_data_volume_set(double pct)
{
    lane_vol_backend b = vol_backend();
    if (b == LANE_VOL_NONE) return;
    if (pct < 0) pct = 0;
    if (pct > 1) pct = 1;
    char cmd[160];
    int rc;
    if (b == LANE_VOL_PACTL) {
        snprintf(cmd, sizeof cmd,
                 "pactl set-sink-volume @DEFAULT_SINK@ %d%% >/dev/null 2>&1",
                 (int)(pct * 100 + 0.5));
        rc = system(cmd);
    } else if (b == LANE_VOL_WPCTL) {
        snprintf(cmd, sizeof cmd,
                 "wpctl set-volume @DEFAULT_AUDIO_SINK@ %.2f >/dev/null 2>&1",
                 pct);
        rc = system(cmd);
    } else {
        snprintf(cmd, sizeof cmd,
                 "amixer set Master %d%% >/dev/null 2>&1",
                 (int)(pct * 100 + 0.5));
        rc = system(cmd);
    }
    (void)rc;
}

void lane_data_volume_set_muted(int muted)
{
    lane_vol_backend b = vol_backend();
    if (b == LANE_VOL_NONE) return;
    char cmd[160];
    int rc;
    if (b == LANE_VOL_PACTL) {
        snprintf(cmd, sizeof cmd,
                 "pactl set-sink-mute @DEFAULT_SINK@ %d >/dev/null 2>&1",
                 muted ? 1 : 0);
        rc = system(cmd);
    } else if (b == LANE_VOL_WPCTL) {
        snprintf(cmd, sizeof cmd,
                 "wpctl set-mute @DEFAULT_AUDIO_SINK@ %d >/dev/null 2>&1",
                 muted ? 1 : 0);
        rc = system(cmd);
    } else {
        snprintf(cmd, sizeof cmd, "amixer set Master %s >/dev/null 2>&1",
                 muted ? "mute" : "unmute");
        rc = system(cmd);
    }
    (void)rc;
}

/* ── ping ────────────────────────────────────────────────────────── */

static const char *ping_hosts_file(void)
{
    static char path[256];
    if (!path[0]) {
        const char *home = getenv("HOME");
        snprintf(path, sizeof path, "%s/.config/lane/ping-hosts.conf",
                 home ? home : "/tmp");
    }
    return path;
}

void lane_ping_load(lane_ping_hosts *out)
{
    memset(out, 0, sizeof *out);
    char *content = lane_util_read_file(ping_hosts_file(), 0);
    if (!content) {
        snprintf(out->list[0], sizeof out->list[0], "1.1.1.1");
        snprintf(out->list[1], sizeof out->list[1], "8.8.8.8");
        snprintf(out->list[2], sizeof out->list[2], "google.com");
        out->n = 3;
        snprintf(out->active, sizeof out->active, "1.1.1.1");
        return;
    }
    for (char *line = strtok(content, "\n"); line;
         line = strtok(NULL, "\n")) {
        char *t = lane_util_trim(line);
        if (!*t) continue;
        const char *host = t;
        int is_active = 0;
        if (*host == '*') {
            is_active = 1;
            host++;
        }
        if (out->n >= LANE_PING_MAX_HOSTS) continue;
        snprintf(out->list[out->n], sizeof out->list[0], "%s", host);
        if (is_active)
            snprintf(out->active, sizeof out->active, "%s", host);
        out->n++;
    }
    free(content);
    if (out->n == 0) {
        snprintf(out->list[0], sizeof out->list[0], "1.1.1.1");
        snprintf(out->list[1], sizeof out->list[1], "8.8.8.8");
        snprintf(out->list[2], sizeof out->list[2], "google.com");
        out->n = 3;
        snprintf(out->active, sizeof out->active, "1.1.1.1");
        return;
    }
    if (!out->active[0])
        snprintf(out->active, sizeof out->active, "%s", out->list[0]);
}

void lane_ping_save(const lane_ping_hosts *h)
{
    char buf[LANE_PING_MAX_HOSTS * 66];
    size_t used = 0;
    buf[0] = '\0';
    for (int i = 0; i < h->n; i++) {
        int w = snprintf(buf + used, sizeof buf - used, "%s%s\n",
                         strcmp(h->list[i], h->active) == 0 ? "*" : "",
                         h->list[i]);
        if (w < 0 || (size_t)w >= sizeof buf - used) break;
        used += (size_t)w;
    }
    char dir[256];
    snprintf(dir, sizeof dir, "%s", ping_hosts_file());
    char *slash = strrchr(dir, '/');
    if (slash) {
        *slash = '\0';
        for (char *p = dir + 1; *p; p++) {
            if (*p == '/') {
                *p = '\0';
                mkdir(dir, 0755);
                *p = '/';
            }
        }
        mkdir(dir, 0755);
    }
    lane_util_write_file(ping_hosts_file(), buf);
}

int lane_ping_add(lane_ping_hosts *st, const char *host)
{
    if (!host) return 0;
    char clean[64];
    snprintf(clean, sizeof clean, "%s", host);
    char *t = lane_util_trim(clean);
    if (!*t) return 0;
    for (int i = 0; i < st->n; i++)
        if (strcmp(st->list[i], t) == 0) return 0;
    if (st->n >= LANE_PING_MAX_HOSTS) return 0;
    snprintf(st->list[st->n], sizeof st->list[0], "%s", t);
    st->n++;
    snprintf(st->active, sizeof st->active, "%s", t);
    lane_ping_save(st);
    return 1;
}

int lane_ping_set_active(lane_ping_hosts *st, const char *host)
{
    for (int i = 0; i < st->n; i++) {
        if (strcmp(st->list[i], host) == 0) {
            snprintf(st->active, sizeof st->active, "%s", host);
            lane_ping_save(st);
            return 1;
        }
    }
    return 0;
}

void lane_ping_async(const char *host)
{
    if (!host || !*host) return;
    char cmd[256];
    snprintf(cmd, sizeof cmd,
             "(LC_ALL=C ping -c1 -W1 %s 2>/dev/null "
             "| grep -o 'time=[0-9.]*' | cut -d= -f2 > %s.tmp; "
             "echo $(date +%%s) >> %s.tmp; mv %s.tmp %s) &",
             host, "/tmp/lanetk-ping.txt", "/tmp/lanetk-ping.txt",
             "/tmp/lanetk-ping.txt", "/tmp/lanetk-ping.txt");
    int rc = system(cmd);
    (void)rc;
}

int lane_ping_read(int max_age, lane_ping_result *out)
{
    char *content = lane_util_read_file("/tmp/lanetk-ping.txt", 0);
    if (!content) return 0;
    char lines[2][64] = { "", "" };
    int n = 0;
    for (char *line = strtok(content, "\n"); line;
         line = strtok(NULL, "\n")) {
        if (n < 2)
            snprintf(lines[n], sizeof lines[0], "%s", lane_util_trim(line));
        else {
            snprintf(lines[0], sizeof lines[0], "%s", lines[1]);
            snprintf(lines[1], sizeof lines[0], "%s", lane_util_trim(line));
        }
        n++;
    }
    free(content);
    if (n < 2) return 0;

    out->ms = strtod(lines[0], NULL);
    long ts = strtol(lines[1], NULL, 10);
    if (ts <= 0) return 0;
    out->age = (long)time(NULL) - ts;
    if (out->age > max_age) return 0;
    return 1;
}
