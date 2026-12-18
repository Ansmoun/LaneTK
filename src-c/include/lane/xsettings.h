#ifndef LANE_XSETTINGS_H
#define LANE_XSETTINGS_H

#include "lane/server.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Proveedor XSETTINGS minimo (brecha B5 del roadmap DE-PARIDAD).
 *
 * Crea una ventana de servicio, toma la seleccion _XSETTINGS_S<N>
 * (N = numero de pantalla) y publica _XSETTINGS_SETTINGS en formato
 * del spec XSETTINGS 0.5: byteorder LSBFirst, entradas
 * STRING/CARDINAL/INT con serial incremental. Los clientes GTK/Qt
 * externos leen ahi tema, fuente y cursor de Lane.
 *
 * Cada lane_xsettings_set_* actualiza la propiedad e incrementa el
 * serial (hot-reload de los consumidores). */

int lane_xsettings_init(lane_server *s);
void lane_xsettings_free(lane_server *s);

/* 0 = ok, -1 = error. Serial incrementa y republish en cada set. */
int lane_xsettings_set_string(const char *name, const char *value);
int lane_xsettings_set_int(const char *name, int value);
int lane_xsettings_set_color(const char *name, int r, int g, int b,
                             int a);

int lane_xsettings_active(void);
unsigned lane_xsettings_serial(void);

#ifdef __cplusplus
}
#endif

#endif
