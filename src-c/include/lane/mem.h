#ifndef LANE_MEM_H
#define LANE_MEM_H

#include "lane/server.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Instrumentacion opcional de memoria (lib/mem.lua). attach solo
 * hace algo si LANETK_MEM_DEBUG=1|true; en ese caso registra un
 * timer que loguea RSS cada 60s. */

void lane_mem_attach(lane_server *s, const char *label);
void lane_mem_detach(void);
long lane_mem_rss_kb(void);

#ifdef __cplusplus
}
#endif

#endif
