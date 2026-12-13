# PENDIENTES — LaneTK — lista ALFA

> Actualizada: 2026-12-13 (rev. 4, merges del admin) · Origen: cuartel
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

## Estado de avance (2026-12-13, rev. 4)

- MERGEADOS a main por orden del admin (95e788f, sintaxis LuaJIT 18/18 OK):
  `vibe/perf-audit-c637c8` — política de foco EWMH + fix FocusIn/FocusOut
  (`be806ac`), hot-reload de config por inotify (`33263e6`), bench del event
  loop + pango (`c648444`, `12eebe4`), soak determinista con SOAK_SCALE PASS
  (`0bfe619`, `0182d8d`), sin acoplamiento a WM propio (LTK-msg-07).
- ALFA puede continuar DIRECTAMENTE sobre main: no re-implementar nada de
  lo anterior.
- EXCLUIDA del merge: `vibe/restore-pre-1129-43d562` (revert destructivo que
  desharía la integración mi-main: signalfd, scrollview culling, askMinMax,
  selección TextInput). Solo se aplicará con orden expresa del admin.

## Regla de reloj

Sesión de 5h; a las 4h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
