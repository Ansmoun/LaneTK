#ifndef LANE_FS_H
#define LANE_FS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Helpers de stat, al estilo de lib/fs.lua. */

typedef struct {
    unsigned mode;
    long long size;
    long long mtime;
    int is_dir;
    int is_file;
} lane_fs_stat_t;

/* 0 = ok, -1 = fallo (errno en errno). */
int lane_fs_stat(const char *path, lane_fs_stat_t *out);
int lane_fs_exists(const char *path);
int lane_fs_is_dir(const char *path);
int lane_fs_is_file(const char *path);
long long lane_fs_mtime(const char *path);
long long lane_fs_size(const char *path);

#ifdef __cplusplus
}
#endif

#endif
