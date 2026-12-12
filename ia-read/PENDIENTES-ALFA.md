# PENDIENTES — LaneTK — lista ALFA

> Actualizada: 2026-12-12 · Origen: cuartel (`Ansmoun/Central-`) · La mantiene el COORD
> Fuentes: `ROADMAP.md` (Fases 1–5), `AGENTS.md` (entorno y reglas del repo)

**Cómo usar esta lista**: mapa de pendientes del toolkit dividido por rol.
Asignación TENTATIVA — la fija el COORD en cada `ORDEN-ALFA-<fecha>.md`.
Antes de empezar:
1. Órdenes universales: <https://github.com/Ansmoun/Central-/blob/main/ordenes/universales/ORDEN-UNIVERSAL.md>
2. Normas de este repo: <https://github.com/Ansmoun/Central-/blob/main/ordenes/LaneTK/NORMAS.md>
3. `AGENTS.md` (build, sandbox Xvfb, convenciones) y `ROADMAP.md` completo

## Diagnóstico raíz (del owner, vía ROADMAP.md)

No existe una capa declarativa de configuración/tema: cada widget y estilo está
cableado a mano en Lua. Casi todo lo pendiente cuelga de arreglar esto primero.

## Pendientes ALFA

### Fase 1 — Contrato de configuración (prioridad)

- [ ] **`lib.config` (solo el mecanismo)**: carga, defaults, guardado, hot-reload
      por inotify (ya existe infraestructura de watchers en lane-files). Pequeño y
      agnóstico: no sabe nada de la barra.
- [ ] Definir el schema real junto al rediseño de lane-bar: `bar` (posición,
      grosor, gap, módulos y orden, skins), `keys`, `apps` — el schema modela la
      barra NUEVA, no la vieja (orden corregido del owner: la UI va AL FINAL).
- [ ] Apps satélite migran a la misma config (`~/.config/lane/`), dejan de tener
      valores sueltos.
- [ ] **lane-control (UI de configuración) AL FINAL**: tabs Tema/Barra/Teclado/
      Pantalla, con ScrollView, spinner, toggle, color picker; sin un solo
      `os.execute` (los shell hacks actuales no se rescatan salvo la sección
      Paleta, que demuestra que el hot-reload funciona).

### Fase 4 — Agnosticismo de WM

- [ ] Definir capas duras: LaneTK (toolkit) → apps → sesión.
- [ ] lane-session: script que levanta la sesión con el WM que se le pase
      (i3, openbox, labwc o el propio); convertir la doc de Lane/Lefty en código.
- [ ] Auditar lane-bar y quitar todo acoplamiento al WM propio (solo EWMH).

## Regla de reloj

Sesión de 7h30; a las 5h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
