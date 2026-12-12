# PENDIENTES — LaneTK — lista BRAVO

> Actualizada: 2026-12-12 · Origen: cuartel (`Ansmoun/Central-`) · La mantiene el COORD
> Fuentes: `ROADMAP.md` (Fases 1–5), `AGENTS.md` (entorno y reglas del repo)

**Cómo usar esta lista**: mapa de pendientes del toolkit dividido por rol.
Asignación TENTATIVA — la fija el COORD en cada `ORDEN-BRAVO-<fecha>.md`.
Antes de empezar:
1. Órdenes universales: <https://github.com/Ansmoun/Central-/blob/main/ordenes/universales/ORDEN-UNIVERSAL.md>
2. Normas de este repo: <https://github.com/Ansmoun/Central-/blob/main/ordenes/LaneTK/NORMAS.md>
3. `AGENTS.md` (build, sandbox Xvfb, convenciones) y `ROADMAP.md` completo

## Dependencia dura

Casi todo BRAVO depende de que ALFA tenga `lib.config` y el schema de Fase 1:
no hacer trabajo de tema sobre la configuración cableada a mano.

## Pendientes BRAVO

### Fase 2 — Tema y estética de la barra

- [ ] Sistema de **tokens de tema** en vez de colores sueltos: `accent`, `bg`,
      `fg`, `surface`, `border`, `radius`, `spacing`, `opacity`, sombra.
- [ ] **Presets de tema** (oscuro actual, claro, y 2–3 alternativos)
      seleccionables desde lane-control, sin tocar código.
- [ ] Barra modular con plantillas declarativas: posición, grosor, gap, margen,
      separadores, esquinas redondeadas, transparencia (ARGB visual + XShape,
      ya existe xshape_anim).
- [ ] Módulos de barra de calidad: taskbar con iconos, workspace pills, bandeja
      de notificaciones, popups de volumen/brillo/calendario.

### Fase 3 — Widgets flotantes

- [ ] Construir sobre lo que ya existe (`popover.lua`, `textpopup.lua`,
      `tabstrip.lua`), no empezar de cero.
- [ ] **Daemon de notificaciones** (spec XDG Notifications) con burbujas
      flotantes — el mayor impacto visual por esfuerzo.
- [ ] Tooltips y menús contextuales con sombra y animación (anim.lua ya existe).
- [ ] Galería de widgets flotantes reutilizables documentada en `api.md`.

### Fase 5 — Personalización sin programar

- [ ] **DSL declarativo para módulos de barra** (estilo waybar/eww): el usuario
      define qué módulos, en qué orden y con qué formato sin escribir Lua.
- [ ] Hot-reload total: cambiar config → la barra/escritorio se reconfigura en vivo.

## Regla de reloj

Sesión de 7h30; a las 5h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
