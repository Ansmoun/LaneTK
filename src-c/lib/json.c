#include "lane/json.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define JSON_MAX_DEPTH 64

typedef struct {
    const char *s;
    size_t len, pos;
    int depth;
} json_parser;

static void jskip_ws(json_parser *p)
{
    while (p->pos < p->len) {
        char c = p->s[p->pos];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') p->pos++;
        else break;
    }
}

static lane_json *jnew(lane_json_type t)
{
    lane_json *j = calloc(1, sizeof *j);
    if (j) j->type = t;
    return j;
}

void lane_json_free(lane_json *j)
{
    if (!j) return;
    free(j->str);
    for (int i = 0; i < j->n; i++) {
        lane_json_free(j->items[i]);
        if (j->keys) free(j->keys[i]);
    }
    free(j->items);
    free(j->keys);
    free(j);
}

static lane_json *jparse_value(json_parser *p);

static int jutf8_encode(char *out, unsigned int cp)
{
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | (cp >> 18));
    out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}

static char *jparse_string_raw(json_parser *p)
{
    if (p->pos >= p->len || p->s[p->pos] != '"') return NULL;
    p->pos++;
    char *out = malloc(p->len - p->pos + 1);
    if (!out) return NULL;
    size_t j = 0;
    while (p->pos < p->len) {
        char c = p->s[p->pos++];
        if (c == '"') {
            out[j] = '\0';
            return out;
        }
        if (c != '\\') {
            out[j++] = c;
            continue;
        }
        if (p->pos >= p->len) break;
        char e = p->s[p->pos++];
        switch (e) {
        case '"': out[j++] = '"'; break;
        case '\\': out[j++] = '\\'; break;
        case '/': out[j++] = '/'; break;
        case 'b': out[j++] = '\b'; break;
        case 'f': out[j++] = '\f'; break;
        case 'n': out[j++] = '\n'; break;
        case 'r': out[j++] = '\r'; break;
        case 't': out[j++] = '\t'; break;
        case 'u': {
            if (p->pos + 4 > p->len) goto fail;
            unsigned int cp = 0;
            for (int i = 0; i < 4; i++) {
                char h = p->s[p->pos++];
                cp <<= 4;
                if (h >= '0' && h <= '9') cp |= (unsigned)(h - '0');
                else if (h >= 'a' && h <= 'f') cp |= (unsigned)(h - 'a' + 10);
                else if (h >= 'A' && h <= 'F') cp |= (unsigned)(h - 'A' + 10);
                else goto fail;
            }
            /* Surrogados: UTF-16 -> codepoint */
            if (cp >= 0xD800 && cp <= 0xDBFF && p->pos + 6 <= p->len &&
                p->s[p->pos] == '\\' && p->s[p->pos + 1] == 'u') {
                unsigned int lo = 0;
                int ok = 1;
                for (int i = 0; i < 4; i++) {
                    char h = p->s[p->pos + 2 + i];
                    lo <<= 4;
                    if (h >= '0' && h <= '9') lo |= (unsigned)(h - '0');
                    else if (h >= 'a' && h <= 'f')
                        lo |= (unsigned)(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F')
                        lo |= (unsigned)(h - 'A' + 10);
                    else { ok = 0; break; }
                }
                if (ok && lo >= 0xDC00 && lo <= 0xDFFF) {
                    p->pos += 6;
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                }
            }
            j += (size_t)jutf8_encode(out + j, cp);
            break;
        }
        default: goto fail;
        }
    }
fail:
    free(out);
    return NULL;
}

static lane_json *jparse_value(json_parser *p)
{
    if (p->depth >= JSON_MAX_DEPTH) return NULL;
    jskip_ws(p);
    if (p->pos >= p->len) return NULL;
    char c = p->s[p->pos];

    if (c == '{') {
        p->pos++;
        p->depth++;
        lane_json *obj = jnew(LANE_JSON_OBJ);
        if (!obj) return NULL;
        int cap = 0;
        jskip_ws(p);
        if (p->pos < p->len && p->s[p->pos] == '}') {
            p->pos++;
            p->depth--;
            return obj;
        }
        for (;;) {
            jskip_ws(p);
            char *key = jparse_string_raw(p);
            if (!key) goto obj_fail;
            jskip_ws(p);
            if (p->pos >= p->len || p->s[p->pos] != ':') {
                free(key);
                goto obj_fail;
            }
            p->pos++;
            lane_json *val = jparse_value(p);
            if (!val) {
                free(key);
                goto obj_fail;
            }
            if (obj->n >= cap) {
                cap = cap ? cap * 2 : 8;
                lane_json **ni = realloc(obj->items,
                                         (size_t)cap * sizeof *ni);
                char **nk = realloc(obj->keys, (size_t)cap * sizeof *nk);
                if (!ni || !nk) {
                    if (ni) obj->items = ni;
                    if (nk) obj->keys = nk;
                    free(key);
                    lane_json_free(val);
                    goto obj_fail;
                }
                obj->items = ni;
                obj->keys = nk;
            }
            obj->keys[obj->n] = key;
            obj->items[obj->n] = val;
            obj->n++;
            jskip_ws(p);
            if (p->pos < p->len && p->s[p->pos] == ',') {
                p->pos++;
                continue;
            }
            if (p->pos < p->len && p->s[p->pos] == '}') {
                p->pos++;
                p->depth--;
                return obj;
            }
            goto obj_fail;
        }
obj_fail:
        lane_json_free(obj);
        return NULL;
    }

    if (c == '[') {
        p->pos++;
        p->depth++;
        lane_json *arr = jnew(LANE_JSON_ARR);
        if (!arr) return NULL;
        int cap = 0;
        jskip_ws(p);
        if (p->pos < p->len && p->s[p->pos] == ']') {
            p->pos++;
            p->depth--;
            return arr;
        }
        for (;;) {
            lane_json *val = jparse_value(p);
            if (!val) goto arr_fail;
            if (arr->n >= cap) {
                cap = cap ? cap * 2 : 8;
                lane_json **ni = realloc(arr->items,
                                         (size_t)cap * sizeof *ni);
                if (!ni) {
                    lane_json_free(val);
                    goto arr_fail;
                }
                arr->items = ni;
            }
            arr->items[arr->n++] = val;
            jskip_ws(p);
            if (p->pos < p->len && p->s[p->pos] == ',') {
                p->pos++;
                continue;
            }
            if (p->pos < p->len && p->s[p->pos] == ']') {
                p->pos++;
                p->depth--;
                return arr;
            }
            goto arr_fail;
        }
arr_fail:
        lane_json_free(arr);
        return NULL;
    }

    if (c == '"') {
        char *s = jparse_string_raw(p);
        if (!s) return NULL;
        lane_json *j = jnew(LANE_JSON_STR);
        if (!j) {
            free(s);
            return NULL;
        }
        j->str = s;
        return j;
    }

    if (c == 't' && p->pos + 4 <= p->len &&
        strncmp(p->s + p->pos, "true", 4) == 0) {
        p->pos += 4;
        lane_json *j = jnew(LANE_JSON_BOOL);
        if (j) j->b = 1;
        return j;
    }
    if (c == 'f' && p->pos + 5 <= p->len &&
        strncmp(p->s + p->pos, "false", 5) == 0) {
        p->pos += 5;
        lane_json *j = jnew(LANE_JSON_BOOL);
        if (j) j->b = 0;
        return j;
    }
    if (c == 'n' && p->pos + 4 <= p->len &&
        strncmp(p->s + p->pos, "null", 4) == 0) {
        p->pos += 4;
        return jnew(LANE_JSON_NULL);
    }

    /* numero */
    {
        char *end = NULL;
        double v = strtod(p->s + p->pos, &end);
        if (end == p->s + p->pos) return NULL;
        p->pos = (size_t)(end - p->s);
        lane_json *j = jnew(LANE_JSON_NUM);
        if (j) j->num = v;
        return j;
    }
}

lane_json *lane_json_parse_len(const char *s, size_t len)
{
    if (!s) return NULL;
    json_parser p = { .s = s, .len = len, .pos = 0, .depth = 0 };
    lane_json *j = jparse_value(&p);
    if (!j) return NULL;
    jskip_ws(&p);
    if (p.pos != p.len) {
        lane_json_free(j);
        return NULL;
    }
    return j;
}

lane_json *lane_json_parse(const char *s)
{
    if (!s) return NULL;
    return lane_json_parse_len(s, strlen(s));
}

const lane_json *lane_json_get(const lane_json *obj, const char *key)
{
    if (!obj || obj->type != LANE_JSON_OBJ || !key) return NULL;
    for (int i = 0; i < obj->n; i++)
        if (obj->keys[i] && strcmp(obj->keys[i], key) == 0)
            return obj->items[i];
    return NULL;
}

const char *lane_json_str(const lane_json *j)
{
    return (j && j->type == LANE_JSON_STR) ? j->str : NULL;
}

double lane_json_num(const lane_json *j)
{
    return (j && j->type == LANE_JSON_NUM) ? j->num : 0.0;
}

int lane_json_bool(const lane_json *j)
{
    return (j && j->type == LANE_JSON_BOOL) ? j->b : 0;
}

int lane_json_len(const lane_json *j)
{
    return (j && (j->type == LANE_JSON_ARR || j->type == LANE_JSON_OBJ))
               ? j->n
               : 0;
}

const lane_json *lane_json_at(const lane_json *arr, int i)
{
    if (!arr || arr->type != LANE_JSON_ARR || i < 0 || i >= arr->n)
        return NULL;
    return arr->items[i];
}

/* ── encoder ───────────────────────────────────────────────────── */

typedef struct {
    char *buf;
    size_t len, cap;
} sbuf;

static int sb_put(sbuf *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->cap) {
        size_t ncap = b->cap ? b->cap * 2 : 256;
        while (ncap < b->len + n + 1) ncap *= 2;
        char *nb = realloc(b->buf, ncap);
        if (!nb) return -1;
        b->buf = nb;
        b->cap = ncap;
    }
    memcpy(b->buf + b->len, s, n);
    b->len += n;
    b->buf[b->len] = '\0';
    return 0;
}

static int sb_puts(sbuf *b, const char *s)
{
    return sb_put(b, s, strlen(s));
}

static int sb_put_json_str(sbuf *b, const char *s)
{
    if (sb_puts(b, "\"") != 0) return -1;
    for (; *s; s++) {
        char c = *s;
        const char *esc = NULL;
        switch (c) {
        case '"': esc = "\\\""; break;
        case '\\': esc = "\\\\"; break;
        case '\n': esc = "\\n"; break;
        case '\r': esc = "\\r"; break;
        case '\t': esc = "\\t"; break;
        case '\b': esc = "\\b"; break;
        case '\f': esc = "\\f"; break;
        default:
            if ((unsigned char)c < 0x20) {
                char tmp[8];
                snprintf(tmp, sizeof tmp, "\\u%04x", (unsigned char)c);
                if (sb_puts(b, tmp) != 0) return -1;
                continue;
            }
            if (sb_put(b, &c, 1) != 0) return -1;
            continue;
        }
        if (sb_puts(b, esc) != 0) return -1;
    }
    return sb_puts(b, "\"");
}

static int jencode(const lane_json *j, sbuf *b)
{
    if (!j) return sb_puts(b, "null");
    switch (j->type) {
    case LANE_JSON_NULL: return sb_puts(b, "null");
    case LANE_JSON_BOOL: return sb_puts(b, j->b ? "true" : "false");
    case LANE_JSON_NUM: {
        char tmp[48];
        if (j->num == (double)(long long)j->num &&
            j->num > -1e15 && j->num < 1e15) {
            snprintf(tmp, sizeof tmp, "%lld", (long long)j->num);
        } else {
            snprintf(tmp, sizeof tmp, "%.17g", j->num);
        }
        return sb_puts(b, tmp);
    }
    case LANE_JSON_STR: return sb_put_json_str(b, j->str ? j->str : "");
    case LANE_JSON_ARR: {
        if (sb_puts(b, "[") != 0) return -1;
        for (int i = 0; i < j->n; i++) {
            if (i && sb_puts(b, ",") != 0) return -1;
            if (jencode(j->items[i], b) != 0) return -1;
        }
        return sb_puts(b, "]");
    }
    case LANE_JSON_OBJ: {
        if (sb_puts(b, "{") != 0) return -1;
        for (int i = 0; i < j->n; i++) {
            if (i && sb_puts(b, ",") != 0) return -1;
            if (sb_put_json_str(b, j->keys[i] ? j->keys[i] : "") != 0)
                return -1;
            if (sb_puts(b, ":") != 0) return -1;
            if (jencode(j->items[i], b) != 0) return -1;
        }
        return sb_puts(b, "}");
    }
    }
    return -1;
}

char *lane_json_encode(const lane_json *j)
{
    sbuf b = { NULL, 0, 0 };
    if (jencode(j, &b) != 0) {
        free(b.buf);
        return NULL;
    }
    if (!b.buf) {
        b.buf = strdup("null");
    }
    return b.buf;
}

lane_json *lane_json_new_str(const char *s)
{
    lane_json *j = jnew(LANE_JSON_STR);
    if (!j) return NULL;
    j->str = strdup(s ? s : "");
    if (!j->str) {
        free(j);
        return NULL;
    }
    return j;
}

lane_json *lane_json_new_num(double v)
{
    lane_json *j = jnew(LANE_JSON_NUM);
    if (j) j->num = v;
    return j;
}

lane_json *lane_json_new_bool(int v)
{
    lane_json *j = jnew(LANE_JSON_BOOL);
    if (j) j->b = v ? 1 : 0;
    return j;
}

lane_json *lane_json_new_obj(void)
{
    return jnew(LANE_JSON_OBJ);
}

lane_json *lane_json_new_arr(void)
{
    return jnew(LANE_JSON_ARR);
}

int lane_json_obj_set(lane_json *obj, const char *key, lane_json *val)
{
    if (!obj || obj->type != LANE_JSON_OBJ || !key || !val) return -1;
    for (int i = 0; i < obj->n; i++) {
        if (obj->keys[i] && strcmp(obj->keys[i], key) == 0) {
            if (obj->items[i] == val) return 0;
            lane_json_free(obj->items[i]);
            obj->items[i] = val;
            return 0;
        }
    }
    char *key_copy = strdup(key);
    if (!key_copy) return -1;
    lane_json **ni = realloc(obj->items,
                             ((size_t)obj->n + 1) * sizeof *ni);
    if (!ni) {
        free(key_copy);
        return -1;
    }
    obj->items = ni;
    char **nk = realloc(obj->keys, ((size_t)obj->n + 1) * sizeof *nk);
    if (!nk) {
        free(key_copy);
        return -1;
    }
    obj->keys = nk;
    obj->keys[obj->n] = key_copy;
    obj->items[obj->n] = val;
    obj->n++;
    return 0;
}

int lane_json_arr_push(lane_json *arr, lane_json *val)
{
    if (!arr || arr->type != LANE_JSON_ARR || !val) return -1;
    lane_json **ni = realloc(arr->items,
                             ((size_t)arr->n + 1) * sizeof *ni);
    if (!ni) return -1;
    arr->items = ni;
    arr->items[arr->n++] = val;
    return 0;
}
