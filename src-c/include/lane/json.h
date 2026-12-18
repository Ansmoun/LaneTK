#ifndef LANE_JSON_H
#define LANE_JSON_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* JSON parser/encoder tolerante (lib/helpers/json.lua). Fail-soft:
 * entrada corrupta = NULL, jamas crash. Tope de profundidad 64. */

typedef enum {
    LANE_JSON_NULL,
    LANE_JSON_BOOL,
    LANE_JSON_NUM,
    LANE_JSON_STR,
    LANE_JSON_ARR,
    LANE_JSON_OBJ
} lane_json_type;

typedef struct lane_json lane_json;
struct lane_json {
    lane_json_type type;
    int b;          /* BOOL */
    double num;     /* NUM */
    char *str;      /* STR */
    lane_json **items;   /* ARR: valores; OBJ: valores */
    char **keys;         /* OBJ: claves (items[i] <=> keys[i]) */
    int n;
};

/* Devuelve NULL si la entrada no es JSON valido (se permite texto
 * antes/despues? NO: debe ser un valor JSON exacto). */
lane_json *lane_json_parse(const char *s);
lane_json *lane_json_parse_len(const char *s, size_t len);
void lane_json_free(lane_json *j);

/* ACCESO (solo lectura, prestado): */
const lane_json *lane_json_get(const lane_json *obj, const char *key);
const char *lane_json_str(const lane_json *j);
double lane_json_num(const lane_json *j);
int lane_json_bool(const lane_json *j);
int lane_json_len(const lane_json *j);
const lane_json *lane_json_at(const lane_json *arr, int i);

/* Encoder: texto malloc'd o NULL. */
char *lane_json_encode(const lane_json *j);

/* Constructores utilitarios (copian). */
lane_json *lane_json_new_str(const char *s);
lane_json *lane_json_new_num(double v);
lane_json *lane_json_new_bool(int v);
lane_json *lane_json_new_obj(void);
lane_json *lane_json_new_arr(void);
int lane_json_obj_set(lane_json *obj, const char *key, lane_json *val);
int lane_json_arr_push(lane_json *arr, lane_json *val);

#ifdef __cplusplus
}
#endif

#endif
