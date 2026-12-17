#ifndef LANE_LOG_H
#define LANE_LOG_H

#define LANE_LOG_QUIET 0
#define LANE_LOG_ERROR 1
#define LANE_LOG_WARN  2
#define LANE_LOG_INFO  3
#define LANE_LOG_DEBUG 4

void lane_log_write(int level, const char *tag, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

#define LANE_LOGE(tag, ...) lane_log_write(LANE_LOG_ERROR, tag, __VA_ARGS__)
#define LANE_LOGW(tag, ...) lane_log_write(LANE_LOG_WARN, tag, __VA_ARGS__)
#define LANE_LOGI(tag, ...) lane_log_write(LANE_LOG_INFO, tag, __VA_ARGS__)
#define LANE_LOGD(tag, ...) lane_log_write(LANE_LOG_DEBUG, tag, __VA_ARGS__)

#endif
