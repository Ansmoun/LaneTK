# PENDIENTES — LaneTK — lista BRAVO

> Actualizada: 2026-12-13 (rev. 3, jornada 5h) · Origen: cuartel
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
- [ ] Tooltips y menús contextuales con sombra y animación — EN RAMA
      `vibe/tooltip-cd3f74` ya existe un widget Tooltip (burbuja flotante con
      fade-in, anchor a widget y pass-through de input, `ac9dfea`): PENDIENTE
      DE MERGE por el COORD; continuar desde ahí, no re-empezar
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

## Estado de avance (2026-12-13)

- Widget Tooltip en rama `vibe/tooltip-cd3f74` (`ac9dfea`) — pendiente de
  merge; siguiente paso: menús contextuales con sombra y animación.
- Dependencia dura vigente: la base de ALFA (foco EWMH, estabilidad) vive en
  `vibe/perf-audit-c637c8` también sin merge — coordinar con COORD.

## Regla de reloj

Sesión de 5h; a las 4h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
