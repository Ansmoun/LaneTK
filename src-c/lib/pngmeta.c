#include "lane/pngmeta.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint8_t PNG_SIG[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a,
                                    '\n' };

/* ── CRC32 (estandar PNG) ──────────────────────────────────────── */

static uint32_t crc32_update(uint32_t crc, const uint8_t *buf, size_t len)
{
    static uint32_t table[256];
    static int table_ready;
    if (!table_ready) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++)
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        table_ready = 1;
    }
    crc ^= 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++)
        crc = table[(crc ^ buf[i]) & 0xFF] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

/* ── lectura de chunks ─────────────────────────────────────────── */

typedef struct {
    uint8_t *data;
    size_t len;
} filebuf;

static int read_file(const char *path, filebuf *fb)
{
    fb->data = NULL;
    fb->len = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return -1;
    }
    long sz = ftell(f);
    if (sz < 8 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return -1;
    }
    uint8_t *data = malloc((size_t)sz);
    if (!data) {
        fclose(f);
        return -1;
    }
    if (fread(data, 1, (size_t)sz, f) != (size_t)sz) {
        free(data);
        fclose(f);
        return -1;
    }
    fclose(f);
    fb->data = data;
    fb->len = (size_t)sz;
    return 0;
}

/* Iterador de chunks: devuelve 1 y rellena type/data_off/data_len si
 * hay un chunk valido en pos; 0 si se acabo; -1 si corrupto. */
static int chunk_at(const filebuf *fb, size_t pos, char type[5],
                    size_t *data_off, uint32_t *data_len)
{
    if (pos == 0) {
        if (fb->len < 8 || memcmp(fb->data, PNG_SIG, 8) != 0) return -1;
        pos = 8;
    }
    if (pos + 8 > fb->len) return 0;
    uint32_t len = ((uint32_t)fb->data[pos] << 24) |
                   ((uint32_t)fb->data[pos + 1] << 16) |
                   ((uint32_t)fb->data[pos + 2] << 8) |
                   (uint32_t)fb->data[pos + 3];
    if (pos + 12 + (size_t)len > fb->len) return -1;
    memcpy(type, fb->data + pos + 4, 4);
    type[4] = '\0';
    *data_off = pos + 8;
    *data_len = len;
    return 1;
}

lane_png_meta *lane_png_meta_read(const char *path)
{
    filebuf fb;
    if (read_file(path, &fb) != 0) return NULL;
    lane_png_meta *m = calloc(1, sizeof *m);
    if (!m) {
        free(fb.data);
        return NULL;
    }
    int cap = 4;
    m->items = malloc((size_t)cap * sizeof *m->items);
    if (!m->items) {
        free(m);
        free(fb.data);
        return NULL;
    }
    size_t pos = 0;
    for (;;) {
        char type[5];
        size_t doff;
        uint32_t dlen;
        int rc = chunk_at(&fb, pos, type, &doff, &dlen);
        if (rc <= 0) break;
        if (dlen > 0 && strcmp(type, "tEXt") == 0) {
            const uint8_t *d = fb.data + doff;
            const uint8_t *nul = memchr(d, '\0', dlen);
            if (nul && nul != d) {
                size_t klen = (size_t)(nul - d);
                if (klen < sizeof m->items->key && m->n < 64) {
                    if (m->n >= cap) {
                        cap *= 2;
                        lane_png_text *ni =
                            realloc(m->items, (size_t)cap * sizeof *ni);
                        if (!ni) break;
                        m->items = ni;
                    }
                    lane_png_text *it = &m->items[m->n];
                    memcpy(it->key, d, klen);
                    it->key[klen] = '\0';
                    size_t vlen = dlen - klen - 1;
                    it->value = malloc(vlen + 1);
                    if (it->value) {
                        memcpy(it->value, nul + 1, vlen);
                        it->value[vlen] = '\0';
                        m->n++;
                    }
                }
            }
        }
        pos = doff + dlen + 4;
    }
    free(fb.data);
    if (m->n == 0) {
        free(m->items);
        free(m);
        return NULL;
    }
    return m;
}

void lane_png_meta_free(lane_png_meta *m)
{
    if (!m) return;
    for (int i = 0; i < m->n; i++) free(m->items[i].value);
    free(m->items);
    free(m);
}

const char *lane_png_meta_get(const lane_png_meta *m, const char *key)
{
    if (!m) return NULL;
    for (int i = 0; i < m->n; i++)
        if (strcmp(m->items[i].key, key) == 0) return m->items[i].value;
    return NULL;
}

/* ── escritura ─────────────────────────────────────────────────── */

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static uint8_t *make_text_chunk(const char *key, const char *value,
                                size_t *out_len)
{
    size_t klen = strlen(key);
    size_t vlen = strlen(value);
    if (klen == 0 || klen > 78) return NULL;
    size_t clen = klen + 1 + vlen;
    uint8_t *chunk = malloc(12 + clen);
    if (!chunk) return NULL;
    put_u32(chunk, (uint32_t)clen);
    memcpy(chunk + 4, "tEXt", 4);
    memcpy(chunk + 8, key, klen);
    chunk[8 + klen] = '\0';
    memcpy(chunk + 8 + klen + 1, value, vlen);
    uint32_t crc = crc32_update(0, chunk + 4, 4 + clen);
    put_u32(chunk + 8 + clen, crc);
    *out_len = 12 + clen;
    return chunk;
}

int lane_png_meta_write(const char *path, const lane_png_text *items, int n)
{
    filebuf fb;
    if (read_file(path, &fb) != 0) return -1;
    if (fb.len < 8 || memcmp(fb.data, PNG_SIG, 8) != 0) {
        free(fb.data);
        return -1;
    }

    /* Recorremos los chunks: conservamos todo salvo los tEXt cuyas
     * claves vamos a reescribir. Los nuevos van tras IHDR. */
    size_t ihdr_end = 0;
    {
        char type[5];
        size_t doff;
        uint32_t dlen;
        if (chunk_at(&fb, 0, type, &doff, &dlen) != 1 ||
            strcmp(type, "IHDR") != 0) {
            free(fb.data);
            return -1;
        }
        ihdr_end = doff + dlen + 4;
    }

    filebuf out = { NULL, 0 };
    out.data = malloc(fb.len + 4096);
    if (!out.data) {
        free(fb.data);
        return -1;
    }
    memcpy(out.data, fb.data, 8);
    out.len = 8;
    memcpy(out.data + out.len, fb.data + 8, ihdr_end - 8);
    out.len = ihdr_end;

    for (int i = 0; i < n; i++) {
        size_t clen;
        uint8_t *chunk = make_text_chunk(items[i].key, items[i].value,
                                         &clen);
        if (!chunk) {
            free(out.data);
            free(fb.data);
            return -1;
        }
        memcpy(out.data + out.len, chunk, clen);
        out.len += clen;
        free(chunk);
    }

    size_t pos = 0;
    for (;;) {
        char type[5];
        size_t doff;
        uint32_t dlen;
        int rc = chunk_at(&fb, pos, type, &doff, &dlen);
        if (rc <= 0) break;
        size_t chunk_total = 8 + (size_t)dlen + 4;
        if (doff >= ihdr_end) {
            int skip = 0;
            if (strcmp(type, "tEXt") == 0) {
                for (int i = 0; i < n; i++) {
                    size_t klen = strlen(items[i].key);
                    if (dlen > klen &&
                        memcmp(fb.data + doff, items[i].key, klen) == 0 &&
                        fb.data[doff + klen] == '\0') {
                        skip = 1;
                        break;
                    }
                }
            }
            if (!skip) {
                memcpy(out.data + out.len, fb.data + pos, chunk_total);
                out.len += chunk_total;
            }
        }
        pos = doff + dlen + 4;
    }
    free(fb.data);

    FILE *f = fopen(path, "wb");
    if (!f) {
        free(out.data);
        return -1;
    }
    size_t wn = fwrite(out.data, 1, out.len, f);
    fclose(f);
    free(out.data);
    return wn == out.len ? 0 : -1;
}
