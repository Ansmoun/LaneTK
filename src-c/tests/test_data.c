#include "lane/data.h"
#include "lane/util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static void test_cpu(void)
{
    lane_data_cpu_reset();
    lane_data_cpu a = lane_data_cpu_sample();
    usleep(120000);
    lane_data_cpu b = lane_data_cpu_sample();

    CHECK(b.usage >= 0.0 && b.usage <= 1.0);
    CHECK(b.n_cores >= 1 && b.n_cores <= LANE_DATA_MAX_CORES);
    CHECK(b.freq_mhz >= 0.0);
    CHECK(b.temp_c == -1 || (b.temp_c > 0 && b.temp_c < 150));
    for (int i = 0; i < LANE_DATA_MAX_CORES; i++) {
        if (b.per_core[i] != 0.0) {
            CHECK(b.per_core[i] > 0.0 && b.per_core[i] <= 1.0);
            break;
        }
    }
    (void)a;

    lane_data_cpu_info info = lane_data_cpu_info_read();
    CHECK(info.model[0] != '\0');
    CHECK(info.uptime_s >= 0.0);
    CHECK(info.loadavg[0] != '\0');

    lane_data_freq_range fr = lane_data_cpu_freq_range();
    CHECK(fr.min > 0 && fr.max >= fr.min);
}

static void test_ram(void)
{
    lane_data_ram r = lane_data_ram_sample();
    CHECK(r.total > 0);
    CHECK(r.free_kb > 0);
    CHECK(r.avail > 0);
    CHECK(r.used >= 0 && r.used <= r.total);
    CHECK(r.pct >= 0.0 && r.pct <= 1.0);
    CHECK(r.swap_total >= 0);
    CHECK(r.swap_pct >= 0.0 && r.swap_pct <= 1.0);

    int sw = lane_data_ram_swappiness();
    CHECK(sw >= 0 && sw <= 100);
    CHECK(lane_data_ram_set_swappiness(60) == 60);

    lane_data_ram_mod mods[8];
    int nm = lane_data_ram_modules(mods, 8);
    CHECK(nm == -1 || nm >= 0);
}

static void test_net(void)
{
    lane_data_net_traffic t = lane_data_net_traffic_days(1);
    CHECK(t.rx >= 0 && t.tx >= 0);
    CHECK(t.n_ifaces >= 0 && t.n_ifaces <= 16);

    lane_data_net_summary sum;
    lane_data_net_summary_read(&sum);
    CHECK(sum.mes.rx >= sum.semana.rx);
    CHECK(sum.semana.rx >= sum.hoy.rx);

    long long rx = -1, tx = -1;
    CHECK(lane_data_net_iface_bytes("lo", &rx, &tx) == 1);
    CHECK(rx >= 0 && tx >= 0);
    rx = -1;
    CHECK(lane_data_net_iface_bytes("noexiste0", &rx, &tx) == 1);

    lane_data_net_iface_info info = lane_data_net_iface_info_read("lo");
    CHECK(strcmp(info.iface, "lo") == 0);
    CHECK(strcmp(info.tipo, "Otro") == 0);
    CHECK(strcmp(info.ip, "-") == 0 || info.ip[0] != '\0');

    info = lane_data_net_iface_info_read("");
    CHECK(strcmp(info.tipo, "-") == 0);
}

static void test_bat(void)
{
    if (!lane_data_bat_available()) {
        lane_data_bat st;
        CHECK(lane_data_bat_sample(&st) == 0);
        return;
    }
    lane_data_bat st;
    CHECK(lane_data_bat_sample(&st) == 1);
    CHECK(st.capacity >= 0 && st.capacity <= 100);
    CHECK(st.status[0] != '\0');
    CHECK(st.power_w >= 0.0);
    CHECK(st.time_hours >= 0.0);
}

static void test_brightness(void)
{
    if (!lane_data_brightness_available()) {
        double pct;
        long cur, max;
        CHECK(lane_data_brightness_sample(&pct, &cur, &max) == 0);
        return;
    }
    double pct = -1;
    long cur = -1, max = -1;
    CHECK(lane_data_brightness_sample(&pct, &cur, &max) == 1);
    CHECK(pct >= 0.0 && pct <= 1.0);
    CHECK(cur >= 0 && max > 0);
}

static void test_disk(void)
{
    lane_data_part parts[16];
    int n = lane_data_disk_partitions(parts, 16);
    CHECK(n >= 1);
    for (int i = 0; i < n; i++) {
        CHECK(parts[i].mount[0] == '/');
        CHECK(parts[i].pct >= 0 && parts[i].pct <= 100);
        if (i > 0)
            CHECK(strcmp(parts[i - 1].mount, parts[i].mount) <= 0);
    }

    lane_data_smart smart;
    CHECK(lane_data_disk_smart_read(&smart) == 0);

    lane_data_disk_smart_trigger(NULL);
    CHECK(lane_data_disk_smart_read(&smart) == 0);
}

static void test_gpu(void)
{
    lane_data_gpu_status gs;
    if (lane_data_gpu_status_read(&gs)) {
        CHECK(gs.freq >= 0.0 && gs.render >= 0.0);
    } else {
        CHECK(1);
    }
    lane_data_gpu_specs specs = lane_data_gpu_specs_read();
    CHECK(specs.min > 0 && specs.max >= specs.min);
    CHECK(specs.boost >= specs.min);
}

static void test_temps(void)
{
    const char *ct = lane_data_temps_find_coretemp();
    lane_data_temps t = lane_data_temps_read();
    if (ct) {
        CHECK(t.core0 >= 0 || t.core1 >= 0 || t.pkg >= 0);
    } else {
        CHECK(t.core0 == -1 && t.core1 == -1 && t.pkg == -1);
    }
    CHECK(t.board == -1 || (t.board > 0 && t.board < 150));

    double c = 0;
    CHECK(lane_data_temps_smart(&c) == 0);
}

static void test_wifi(void)
{
    char *iface = lane_data_wifi_iface();
    CHECK(iface != NULL);
    free(iface);

    char *ssid = lane_data_wifi_ssid();
    CHECK(ssid != NULL);
    free(ssid);

    char bars[64];
    lane_data_wifi_signal_bars(75, bars, sizeof bars);
    CHECK(strstr(bars, "75%") != NULL);
    CHECK(strchr(bars, '%') != NULL);
    lane_data_wifi_signal_bars(0, bars, sizeof bars);
    CHECK(strstr(bars, "0%") != NULL);
    lane_data_wifi_signal_bars(200, bars, sizeof bars);
    CHECK(strstr(bars, "▮") != NULL);
    CHECK(strstr(bars, "▯") == NULL);

    CHECK(lane_data_wifi_find_saved("no-existe-xyz") == 0);
}

static void test_volume(void)
{
    lane_vol_backend b = lane_data_volume_backend();
    CHECK(b >= LANE_VOL_NONE && b <= LANE_VOL_AMIXER);
    double pct;
    int muted;
    if (!lane_data_volume_available()) {
        CHECK(lane_data_volume_sample(&pct, &muted) == 0);
    } else {
        CHECK(lane_data_volume_sample(&pct, &muted) == 1);
        CHECK(pct >= 0.0 && pct <= 1.0);
    }
}

static void test_ping(void)
{
    lane_ping_hosts h;
    lane_ping_load(&h);
    CHECK(h.n == 3);
    CHECK(strcmp(h.list[0], "1.1.1.1") == 0);
    CHECK(strcmp(h.active, "1.1.1.1") == 0);

    CHECK(lane_ping_add(&h, "10.0.0.9") == 1);
    CHECK(h.n == 4);
    CHECK(strcmp(h.active, "10.0.0.9") == 0);
    CHECK(lane_ping_add(&h, "10.0.0.9") == 0);
    CHECK(lane_ping_add(&h, "   ") == 0);
    CHECK(lane_ping_add(&h, NULL) == 0);

    CHECK(lane_ping_set_active(&h, "8.8.8.8") == 1);
    CHECK(strcmp(h.active, "8.8.8.8") == 0);
    CHECK(lane_ping_set_active(&h, "no-existe") == 0);

    lane_ping_hosts h2;
    lane_ping_load(&h2);
    CHECK(h2.n == h.n);
    CHECK(strcmp(h2.active, "8.8.8.8") == 0);

    lane_ping_result pr;
    if (lane_ping_read(5, &pr)) {
        CHECK(pr.ms >= 0.0);
        CHECK(pr.age >= 0 && pr.age <= 5);
    } else {
        CHECK(1);
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    /* HOME a un dir temporal: los paths de ping/traffic se cachean en
     * la primera llamada, así que hay que fijarlo antes que nada. */
    int rc = system("rm -rf /tmp/lane-data-test-home && "
                    "mkdir -p /tmp/lane-data-test-home");
    (void)rc;
    setenv("HOME", "/tmp/lane-data-test-home", 1);

    test_cpu();
    test_ram();
    test_net();
    test_bat();
    test_brightness();
    test_disk();
    test_gpu();
    test_temps();
    test_wifi();
    test_volume();
    test_ping();

    printf("test_data: %d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
