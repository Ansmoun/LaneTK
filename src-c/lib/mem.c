#include "lane/mem.h"
#include "lane/log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int mem_timer = -1;
static lane_server *mem_srv;
static char mem_label[64];

long lane_mem_rss_kb(void)
{
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return 0;
    char line[256];
    long rss = 0;
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "VmRSS:", 6) == 0) {
            sscanf(line + 6, "%ld", &rss);
            break;
        }
    }
    fclose(f);
    return rss;
}

static int mem_enabled(void)
{
    const char *v = getenv("LANETK_MEM_DEBUG");
    return v && (strcmp(v, "1") == 0 || strcmp(v, "true") == 0);
}

static void mem_tick(lane_server *s, void *ud)
{
    (void)s;
    (void)ud;
    LANE_LOGI("mem", "[%s] RSS=%ld KB", mem_label, lane_mem_rss_kb());
}

void lane_mem_attach(lane_server *s, const char *label)
{
    if (!mem_enabled()) return;
    if (mem_timer >= 0 && mem_srv) lane_server_del_timer(mem_srv, mem_timer);
    mem_srv = s;
    snprintf(mem_label, sizeof mem_label, "%s",
             label && *label ? label : "?");
    LANE_LOGI("mem", "[%s] monitor activo (cada 60s)", mem_label);
    mem_timer = lane_server_add_timer(s, 60000, 0, mem_tick, NULL);
}

void lane_mem_detach(void)
{
    if (mem_timer >= 0 && mem_srv) lane_server_del_timer(mem_srv, mem_timer);
    mem_timer = -1;
    mem_srv = NULL;
}
