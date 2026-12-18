#ifndef LANE_DATA_H
#define LANE_DATA_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Samplers de datos del sistema (data en Lua): lecturas de
 * /proc y /sys fail-soft; comandos shell solo donde el Lua los usaba
 * (interaccion humana o lanzamiento en background). */

#define LANE_DATA_MAX_CORES 64

/* ── cpu (data/cpu.lua) ──────────────────────────────────────────── */

typedef struct {
    double usage;
    double per_core[LANE_DATA_MAX_CORES];
    int n_cores;
    double freq_mhz;
    int temp_c;
} lane_data_cpu;

typedef struct {
    char model[128];
    double uptime_s;
    char loadavg[32];
} lane_data_cpu_info;

typedef struct {
    int min;
    int max;
} lane_data_freq_range;

void lane_data_cpu_reset(void);
lane_data_cpu lane_data_cpu_sample(void);
lane_data_cpu_info lane_data_cpu_info_read(void);
lane_data_freq_range lane_data_cpu_freq_range(void);

/* ── ram (data/ram.lua) ──────────────────────────────────────────── */

typedef struct {
    long total, free_kb, avail, used, cached, buffers, srecl, shmem;
    double pct;
    long swap_total, swap_used;
    double swap_pct;
} lane_data_ram;

lane_data_ram lane_data_ram_sample(void);
int lane_data_ram_swappiness(void);
int lane_data_ram_set_swappiness(int v);

typedef struct {
    char size[32], type[32], speed[32], manuf[64], part[64];
} lane_data_ram_mod;

/* -1 = sin dmidecode, sino numero de modulos fisicos. */
int lane_data_ram_modules(lane_data_ram_mod *mods, int max);

/* ── net (data/net.lua) ──────────────────────────────────────────── */

typedef struct {
    char iface[64];
    long long rx, tx;
} lane_data_net_bytes;

typedef struct {
    long long rx, tx;
    int n_ifaces;
    lane_data_net_bytes by_net[16];
} lane_data_net_traffic;

typedef struct {
    lane_data_net_traffic hoy, semana, mes;
} lane_data_net_summary;

typedef struct {
    char iface[64];
    char tipo[16];
    char ip[64], gw[64], ssid[65];
} lane_data_net_iface_info;

/* Suma los TSV de los ultimos n dias de ~/.local/share/lane/traffic. */
lane_data_net_traffic lane_data_net_traffic_days(int days);

/* Resumen cacheado 30 s (hoy / semana / mes). */
void lane_data_net_summary_read(lane_data_net_summary *out);

lane_data_net_iface_info lane_data_net_iface_info_read(const char *iface);

/* 1 = ok. */
int lane_data_net_iface_bytes(const char *iface, long long *rx,
                              long long *tx);

/* ── bateria (data/bat.lua) ──────────────────────────────────────── */

typedef struct {
    char base[128];
    char status[32];
    int capacity;
    char capacity_level[32];
    char technology[32], model[64], vendor[64], serial[64];
    int cycle_count;
    int has_temp;
    double temp_c;
    long charge_now, charge_full, charge_full_design;
    long current_now, voltage_now, voltage_min_design;
    double power_w;
    int charge_full_pct;
    double time_hours;
} lane_data_bat;

int lane_data_bat_available(void);
int lane_data_bat_sample(lane_data_bat *out);

/* ── brillo (data/brightness.lua) ────────────────────────────────── */

int lane_data_brightness_available(void);
int lane_data_brightness_sample(double *pct, long *cur, long *max);
void lane_data_brightness_set(int pct);

/* ── disco (data/disk.lua) ───────────────────────────────────────── */

typedef struct {
    char dev[64], size[16], used[16], avail[16];
    int pct;
    char mount[128];
    char fs_type[32];
    char label[64];
} lane_data_part;

/* df -hP + lsblk, ordenado por mount. Devuelve el numero escrito. */
int lane_data_disk_partitions(lane_data_part *parts, int max);

typedef struct {
    int passed;
    double temp;
    long hours, cycles, realloc_bad, pending, offline, crc, load_cycles;
    long long lba_written, lba_read;
    char model_family[64], model_name[64], serial[64], firmware[32];
    long long cap_bytes;
    int rotation;
    char form_factor[32];
    int sec_logical, sec_physical;
    char sata_version[32], sata_link[32];
} lane_data_smart;

/* Lee el TSV de /tmp/lanetk-smart.tsv. 1 = ok. */
int lane_data_disk_smart_read(lane_data_smart *out);

/* Lanza smartctl+jq en background escribiendo el TSV. */
void lane_data_disk_smart_trigger(const char *device);

/* ── gpu (data/gpu.lua) ──────────────────────────────────────────── */

typedef struct {
    double freq, rc6, power, irqs, render, blitter, video;
} lane_data_gpu_status;

typedef struct {
    int min, max, boost;
} lane_data_gpu_specs;

int lane_data_gpu_status_read(lane_data_gpu_status *out);
lane_data_gpu_specs lane_data_gpu_specs_read(void);

/* ── temperaturas (data/temps.lua) ───────────────────────────────── */

typedef struct {
    int core0, core1, pkg, board, x86;
} lane_data_temps;

/* Ruta del hwmon coretemp cacheada, NULL si no existe. */
const char *lane_data_temps_find_coretemp(void);

/* coretemp + thermal zones; -1 = desconocido. */
lane_data_temps lane_data_temps_read(void);

/* Lee /tmp/disk-temp.txt. 1 = ok. */
int lane_data_temps_smart(double *out_c);

/* ── wifi (data/wifi.lua) ────────────────────────────────────────── */

char *lane_data_wifi_iface(void);
char *lane_data_wifi_ssid(void);
void lane_data_wifi_signal_bars(double sig, char *out, size_t cap);
int lane_data_wifi_find_saved(const char *ssid);

/* ── volumen (data/volume.lua) ───────────────────────────────────── */

typedef enum {
    LANE_VOL_NONE = 0,
    LANE_VOL_PACTL,
    LANE_VOL_WPCTL,
    LANE_VOL_AMIXER
} lane_vol_backend;

lane_vol_backend lane_data_volume_backend(void);
int lane_data_volume_available(void);
int lane_data_volume_sample(double *pct, int *muted);
void lane_data_volume_set(double pct);
void lane_data_volume_set_muted(int muted);

/* ── ping (data/ping.lua) ────────────────────────────────────────── */

#define LANE_PING_MAX_HOSTS 16

typedef struct {
    char list[LANE_PING_MAX_HOSTS][64];
    int n;
    char active[64];
} lane_ping_hosts;

void lane_ping_load(lane_ping_hosts *out);
void lane_ping_save(const lane_ping_hosts *h);
int lane_ping_add(lane_ping_hosts *st, const char *host);
int lane_ping_set_active(lane_ping_hosts *st, const char *host);
void lane_ping_async(const char *host);

typedef struct {
    double ms;
    long age;
} lane_ping_result;

/* 1 = ok, 0 = sin dato fresco. */
int lane_ping_read(int max_age, lane_ping_result *out);

#ifdef __cplusplus
}
#endif

#endif
