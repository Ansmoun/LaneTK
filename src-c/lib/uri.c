#include "lane/uri.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ── percent-encoding ──────────────────────────────────────────── */

static int is_unreserved(unsigned char b)
{
    return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') ||
           (b >= '0' && b <= '9') || b == '-' || b == '.' || b == '_' ||
           b == '~' || b == '/';
}

char *lane_uri_file_uri(const char *path)
{
    if (!path || !*path) return NULL;
    if (path[0] != '/') return NULL;
    size_t n = strlen(path);
    char *out = malloc(n * 3 + 8);
    if (!out) return NULL;
    size_t j = 0;
    memcpy(out, "file://", 7);
    j = 7;
    for (size_t i = 0; i < n; i++) {
        unsigned char b = (unsigned char)path[i];
        if (is_unreserved(b)) {
            out[j++] = (char)b;
        } else {
            static const char hex[] = "0123456789ABCDEF";
            out[j++] = '%';
            out[j++] = hex[b >> 4];
            out[j++] = hex[b & 0x0F];
        }
    }
    out[j] = '\0';
    return out;
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

char *lane_uri_to_path(const char *uri)
{
    if (!uri) return NULL;
    if (strncmp(uri, "file://", 7) != 0) return NULL;
    const char *rest = uri + 7;
    if (strncmp(rest, "localhost/", 10) == 0) {
        rest += 9;
    } else if (*rest != '/') {
        return NULL;
    }
    size_t n = strlen(rest);
    char *out = malloc(n + 1);
    if (!out) return NULL;
    size_t j = 0;
    for (size_t i = 0; i < n; i++) {
        if (rest[i] == '%' && i + 2 < n) {
            int h = hexval(rest[i + 1]);
            int l = hexval(rest[i + 2]);
            if (h >= 0 && l >= 0) {
                out[j++] = (char)((h << 4) | l);
                i += 2;
                continue;
            }
        }
        out[j++] = rest[i];
    }
    out[j] = '\0';
    return out;
}

/* ── MD5 (RFC 1321) ────────────────────────────────────────────── */

typedef struct {
    uint32_t a, b, c, d;
    uint64_t total;
    uint8_t buf[64];
    size_t buflen;
} lane_md5_ctx;

static const uint32_t MD5_K[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a,
    0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
    0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340,
    0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8,
    0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
    0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa,
    0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92,
    0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
    0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391
};
static const int MD5_S[64] = { 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                               7, 12, 17, 22, 5, 9,  14, 20, 5, 9,  14, 20,
                               5, 9,  14, 20, 5, 9,  14, 20, 4, 11, 16, 23,
                               4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                               6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21,
                               6, 10, 15, 21 };

static uint32_t rol(uint32_t x, int c)
{
    return (x << c) | (x >> (32 - c));
}

static void md5_block(lane_md5_ctx *ctx, const uint8_t *p)
{
    uint32_t m[16];
    for (int i = 0; i < 16; i++) {
        m[i] = (uint32_t)p[i * 4] | ((uint32_t)p[i * 4 + 1] << 8) |
               ((uint32_t)p[i * 4 + 2] << 16) |
               ((uint32_t)p[i * 4 + 3] << 24);
    }
    uint32_t a = ctx->a, b = ctx->b, c = ctx->c, d = ctx->d;
    for (int i = 0; i < 64; i++) {
        uint32_t f;
        int g;
        if (i < 16) {
            f = (b & c) | (~b & d);
            g = i;
        } else if (i < 32) {
            f = (d & b) | (~d & c);
            g = (5 * i + 1) & 15;
        } else if (i < 48) {
            f = b ^ c ^ d;
            g = (3 * i + 5) & 15;
        } else {
            f = c ^ (b | ~d);
            g = (7 * i) & 15;
        }
        uint32_t tmp = d;
        d = c;
        c = b;
        b = b + rol(a + f + MD5_K[i] + m[g], MD5_S[i]);
        a = tmp;
    }
    ctx->a += a;
    ctx->b += b;
    ctx->c += c;
    ctx->d += d;
}

static void md5_init(lane_md5_ctx *ctx)
{
    ctx->a = 0x67452301;
    ctx->b = 0xefcdab89;
    ctx->c = 0x98badcfe;
    ctx->d = 0x10325476;
    ctx->total = 0;
    ctx->buflen = 0;
}

static void md5_update(lane_md5_ctx *ctx, const uint8_t *data, size_t len)
{
    ctx->total += len;
    while (len > 0) {
        size_t take = 64 - ctx->buflen;
        if (take > len) take = len;
        memcpy(ctx->buf + ctx->buflen, data, take);
        ctx->buflen += take;
        data += take;
        len -= take;
        if (ctx->buflen == 64) {
            md5_block(ctx, ctx->buf);
            ctx->buflen = 0;
        }
    }
}

static void md5_final(lane_md5_ctx *ctx, uint8_t digest[16])
{
    uint64_t bits = ctx->total * 8;
    uint8_t pad = 0x80;
    md5_update(ctx, &pad, 1);
    uint8_t zero = 0;
    while (ctx->buflen != 56) md5_update(ctx, &zero, 1);
    uint8_t lenbuf[8];
    for (int i = 0; i < 8; i++) lenbuf[i] = (uint8_t)(bits >> (8 * i));
    md5_update(ctx, lenbuf, 8);
    for (int i = 0; i < 4; i++) {
        digest[i] = (uint8_t)(ctx->a >> (8 * i));
        digest[4 + i] = (uint8_t)(ctx->b >> (8 * i));
        digest[8 + i] = (uint8_t)(ctx->c >> (8 * i));
        digest[12 + i] = (uint8_t)(ctx->d >> (8 * i));
    }
}

void lane_uri_md5(const void *data, size_t len, char hex[33])
{
    lane_md5_ctx ctx;
    md5_init(&ctx);
    md5_update(&ctx, data, len);
    uint8_t digest[16];
    md5_final(&ctx, digest);
    static const char hexd[] = "0123456789abcdef";
    for (int i = 0; i < 16; i++) {
        hex[i * 2] = hexd[digest[i] >> 4];
        hex[i * 2 + 1] = hexd[digest[i] & 0x0F];
    }
    hex[32] = '\0';
}

void lane_uri_md5_str(const char *s, char hex[33])
{
    lane_uri_md5(s, s ? strlen(s) : 0, hex);
}
