#include "lane/log.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int g_level = LANE_LOG_INFO;
static int g_init = 0;

static void lane_log_init(void)
{
    const char *lv = getenv("LANE_LOG");
    if (lv) {
        if (!strcmp(lv, "debug")) g_level = LANE_LOG_DEBUG;
        else if (!strcmp(lv, "info")) g_level = LANE_LOG_INFO;
        else if (!strcmp(lv, "warn")) g_level = LANE_LOG_WARN;
        else if (!strcmp(lv, "error")) g_level = LANE_LOG_ERROR;
        else if (!strcmp(lv, "quiet")) g_level = LANE_LOG_QUIET;
    }
    g_init = 1;
}

void lane_log_write(int level, const char *tag, const char *fmt, ...)
{
    static const char *names[] = { "?", "ERROR", "WARN ", "INFO ", "DEBUG" };

    if (!g_init) lane_log_init();
    if (level > g_level) return;
    if (level < 0) level = 0;
    if (level > 4) level = 4;

    char stamp[16] = {0};
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(stamp, sizeof stamp, "%H:%M:%S", &tm);

    fprintf(stderr, "[%s %s %s] ", stamp, names[level], tag ? tag : "-");
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    fflush(stderr);
}
