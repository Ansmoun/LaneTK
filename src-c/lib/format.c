#include "lane/format.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

void lane_format_mb(long long kb, char *out, size_t outsz)
{
    if (!out || outsz == 0) return;
    if (kb < 0) kb = 0;
    if (kb >= 1024LL * 1024) {
        snprintf(out, outsz, "%.1f GB", (double)kb / (1024.0 * 1024.0));
    } else if (kb >= 1024) {
        snprintf(out, outsz, "%lld MB", kb / 1024);
    } else {
        snprintf(out, outsz, "0 MB");
    }
}

void lane_format_bytes(long long b, char *out, size_t outsz)
{
    if (!out || outsz == 0) return;
    if (b < 0) b = 0;
    if (b < 1024) {
        snprintf(out, outsz, "%lld B", b);
    } else if (b < 1024LL * 1024) {
        snprintf(out, outsz, "%.1f KB", (double)b / 1024.0);
    } else if (b < 1024LL * 1024 * 1024) {
        snprintf(out, outsz, "%.1f MB",
                 (double)b / (1024.0 * 1024.0));
    } else {
        snprintf(out, outsz, "%.2f GB",
                 (double)b / (1024.0 * 1024.0 * 1024.0));
    }
}

void lane_format_speed(long long bps, char *out, size_t outsz)
{
    if (!out || outsz == 0) return;
    char tmp[64];
    lane_format_bytes(bps, tmp, sizeof tmp);
    snprintf(out, outsz, "%s/s", tmp);
}

void lane_format_uptime(long long secs, char *out, size_t outsz)
{
    if (!out || outsz == 0) return;
    if (secs < 0) secs = 0;
    long long days = secs / 86400;
    long long hours = (secs % 86400) / 3600;
    long long minutes = (secs % 3600) / 60;
    if (days > 0) {
        snprintf(out, outsz, "%lldd %lldh %lldm", days, hours, minutes);
    } else if (hours > 0) {
        snprintf(out, outsz, "%lldh %lldm", hours, minutes);
    } else {
        snprintf(out, outsz, "%lldm", minutes);
    }
}

void lane_format_date(char *out, size_t outsz)
{
    if (!out || outsz == 0) return;
    static const char *dias[] = { "Domingo", "Lunes", "Martes",
                                  "Miercoles", "Jueves", "Viernes",
                                  "Sabado" };
    static const char *meses[] = { "enero", "febrero", "marzo", "abril",
                                   "mayo", "junio", "julio", "agosto",
                                   "septiembre", "octubre", "noviembre",
                                   "diciembre" };
    time_t t = time(NULL);
    struct tm tmv;
    localtime_r(&t, &tmv);
    int wday = tmv.tm_wday;
    snprintf(out, outsz, "%s, %d de %s de %d", dias[wday], tmv.tm_mday,
             meses[tmv.tm_mon], tmv.tm_year + 1900);
}

void lane_format_greeting(int hour, char *out, size_t outsz)
{
    if (!out || outsz == 0) return;
    if (hour < 0) {
        time_t t = time(NULL);
        struct tm tmv;
        localtime_r(&t, &tmv);
        hour = tmv.tm_hour;
    }
    if (hour >= 6 && hour < 12) {
        snprintf(out, outsz, "Buenos dias,");
    } else if (hour >= 12 && hour < 20) {
        snprintf(out, outsz, "Buenas tardes,");
    } else {
        snprintf(out, outsz, "Buenas noches,");
    }
}
