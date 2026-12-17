#include "lane/fs.h"

#include <sys/stat.h>
#include <time.h>

int lane_fs_stat(const char *path, lane_fs_stat_t *out)
{
    if (!path || !*path || !out) return -1;
    struct stat st;
    if (stat(path, &st) != 0) return -1;
    out->mode = (unsigned)st.st_mode;
    out->size = (long long)st.st_size;
    out->mtime = (long long)st.st_mtim.tv_sec;
    out->is_dir = S_ISDIR(st.st_mode) ? 1 : 0;
    out->is_file = S_ISREG(st.st_mode) ? 1 : 0;
    return 0;
}

int lane_fs_exists(const char *path)
{
    lane_fs_stat_t st;
    return lane_fs_stat(path, &st) == 0;
}

int lane_fs_is_dir(const char *path)
{
    lane_fs_stat_t st;
    return lane_fs_stat(path, &st) == 0 && st.is_dir;
}

int lane_fs_is_file(const char *path)
{
    lane_fs_stat_t st;
    return lane_fs_stat(path, &st) == 0 && st.is_file;
}

long long lane_fs_mtime(const char *path)
{
    lane_fs_stat_t st;
    if (lane_fs_stat(path, &st) != 0) return -1;
    return st.mtime;
}

long long lane_fs_size(const char *path)
{
    lane_fs_stat_t st;
    if (lane_fs_stat(path, &st) != 0) return -1;
    return st.size;
}
