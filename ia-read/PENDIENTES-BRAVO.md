# PENDIENTES — LaneTK — lista BRAVO

> Actualizada: 2026-12-13 (rev. 4, merges del admin) · Origen: cuartel
> (`Ansmoun/Central-`) · La mantiene el COORD
> Fuentes: `ROADMAP.md` (Fases 1–5), `AGENTS.md`, orden del administrador de
> 2026-12-12

**Cómo usar esta lista**: mapa de pendientes del toolkit dividido por rol.
Asignación TENTATIVA — la fija el COORD en cada `ORDEN-BRAVO-<fecha>.md`.
Antes de empezar:
1. Órdenes universales: <https://github.com/Ansmoun/Central-/blob/main/ordenes/universales/ORDEN-UNIVERSAL.md>
2. Normas de este repo: <https://github.com/Ansmoun/Central-/blob/main/ordenes/LaneTK/NORMAS.md>
3. Comunicación ALFA↔BRAVO: `Central-/PROTOCOLO.md` §9 (issues `para-ALFA:` /
   `para-BRAVO:`, canal del día, sincronización solo en fronteras de unidad)

## Dependencia dura

BRAVO necesita la base de ALFA (`lib.config`, estabilidad, foco resuelto):
no construir apps nuevas sobre un toolkit inestable.

## Pendientes BRAVO (lista del admin)

### Widgets flotantes y dinámicos (Fase 3 del ROADMAP)

- [ ] Construir sobre `popover.lua`, `textpopup.lua`, `tabstrip.lua` (no de cero)
- [ ] Daemon de notificaciones (spec XDG) con burbujas flotantes
- [ ] Tooltips y menús contextuales con sombra y animación — el widget
      Tooltip ya está MERGEADO en main (`vibe/tooltip-cd3f74`, `ac9dfea`;
      burbuja flotante, fade-in, anchor, pass-through, con spec y ejemplo):
      continuar desde ahí, no re-empezar
- [ ] Galería documentada en `api.md`

### App de configuración estilo Windows 11

- [ ] lane-control rediseñado inspirado en Windows 11: navegación lateral por
      secciones, tarjetas, toggles/sliders/color pickers reales, sin un solo
      `os.execute`; renderiza el schema de `lib.config`

### Apps nuevas del entorno (sobre LaneTK)

- [ ] **Reproductor de música** (app del entorno): diseño data-driven, con
      decisión de backend acordada con el COORD antes de implementar
- [ ] **Editor de texto básico** (app del entorno): abrir/guardar, búsqueda,
      resaltado mínimo; sobre Server/Window de LaneTK

### Temas

- [ ] Sistema de tokens de tema (accent, bg, fg, surface, border, radius...)
      y presets; base para los temas de Lefty y del resto del entorno
- [ ] Temas para Lefty (coordinar con la lista BRAVO de Lefty)

## Estado de avance (2026-12-13, rev. 4)

- MERGEADOS a main por orden del admin (95e788f): Tooltip (`ac9dfea`),
  ContextMenu estilo por consumidor + headers (`d3c5049`), tabstrip
  auto_hide (`d45189f`, versión completa), scrollview on_blank_click
  (`8ce4fb2`) y toda la rama perf-audit (foco EWMH, hot-reload, soak).
  Sintaxis LuaJIT 18/18 OK. La base de ALFA ya está en main: BRAVO puede
  construir apps/widgets directamente sobre main.
- Siguiente paso: menús contextuales con sombra y animación desde el
  Tooltip mergeado.

## Regla de reloj

Sesión de 5h; a las 4h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
