# PENDIENTES — LaneTK — lista ALFA

> Actualizada: 2026-12-13 (rev. 3, jornada 5h) · Origen: cuartel
> (`Ansmoun/Central-`) · La mantiene el COORD
> Fuentes: `ROADMAP.md` (Fases 1–5), `AGENTS.md`, orden del administrador de
> 2026-12-12

**Cómo usar esta lista**: mapa de pendientes del toolkit dividido por rol.
Asignación TENTATIVA — la fija el COORD en cada `ORDEN-ALFA-<fecha>.md`.
Antes de empezar:
1. Órdenes universales: <https://github.com/Ansmoun/Central-/blob/main/ordenes/universales/ORDEN-UNIVERSAL.md>
2. Normas de este repo: <https://github.com/Ansmoun/Central-/blob/main/ordenes/LaneTK/NORMAS.md>
3. Comunicación ALFA↔BRAVO: `Central-/PROTOCOLO.md` §9 (issues `para-ALFA:` /
   `para-BRAVO:`, canal del día, sincronización solo en fronteras de unidad)

## Pendientes ALFA (prioridad del admin)

### Optimización y estabilidad (PRIORIDAD MÁXIMA)

- [ ] Auditoría de rendimiento del toolkit (event loop, repaint, exposure) con
      mediciones; optimizar lo que mida mal
- [ ] Estabilidad: cazar crashes/hangs con sesiones largas en sandbox (Xvfb),
      reproducir, arreglar y dejar test de regresión por caso

### Foco de ventana

- [ ] Resolver los conflictos de foco de ventana (comportamiento de focus
      follow/steal entre ventanas del entorno); definir la política de foco
      vía EWMH y documentarla

### Cambio de gestor de ventanas (Fase 4 del ROADMAP)

- [ ] Capas duras: LaneTK (toolkit) → apps → sesión
- [ ] lane-session: script que levanta la sesión con el WM que se le pase
      (i3, openbox, labwc o el propio); convertir la doc de Lane/Lefty en código
- [ ] Auditar y quitar acoplamiento al WM propio: solo EWMH

### Base de configuración (Fase 1, prerrequisito de casi todo BRAVO)

- [ ] `lib.config`: carga, defaults, guardado, hot-reload por inotify, agnóstico

## Estado de avance (2026-12-13)

- Política de foco EWMH + fix de routing FocusIn/FocusOut: EN RAMA
  `vibe/perf-audit-c637c8` (`be806ac`) — PENDIENTE DE MERGE por el COORD.
- Sin acoplamiento a WM propio (validado bajo JWM): rama anterior, canal
  LTK-msg-07 (`a373313`).
- Soak de estabilidad con SOAK_SCALE, PASS bajo JWM escala 10 (`0182d8d`).
- Requerimiento del COORD: estas ramas esperan revisión/merge antes de que
  ALFA continúe sobre ellas; no re-implementar.

## Regla de reloj

Sesión de 5h; a las 4h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
