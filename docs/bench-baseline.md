# Línea base de rendimiento — árbitro K7 (2026-12-13)

Fuente: tarea K7 de `ordenes/LaneTK/PENDIENTES-ALFA.md` rev.3 (roadmap
`roadmaps/Lane.md` rev.5). El árbitro es `tools/bench-arbitro.sh`; el
presupuesto está dentro del script y lo aplica CI (`.github/workflows/bench.yml`).

## Números ANTES de K7 (sandbox Xvfb :97, bench de 3 s por fase)

```
BENCH fase=A-idle         wall_ms=3000 iters=1   draws=1*  timer_fires=1   cpu_per_iter_us=100.2
BENCH fase=B-timer10hz    wall_ms=2999 iters=30  draws=30  timer_fires=30  cpu_per_iter_us=135.4
BENCH fase=C-damage30hz   wall_ms=3000 iters=91  draws=91  timer_fires=91  cpu_per_iter_us=98.0
SOAK (4 fases) ok=true en todas, fds 4->4, rss 6028->8600 KB, SOAK PASS=1
```

\* el `draws=1` de la fase idle era un full redraw redundante por el Expose
del map (`window.lua` repintaba TODO el árbol con el Expose) más draws
fantasma (invocaciones a `draw()` que salían por early-return contadas como
draws).

## Cambios de la unidad K7

1. `window.lua`: `Expose` blitea el rect expuesto desde el backing store
   (`_blit_expose`); ya no fuerza full redraw. Fallback al camino antiguo
   si no hay backing store.
2. `window.lua`: `_stat_draws` cuenta RENDERS reales (tras el early-return).
3. `bench-eventloop.lua`: la métrica `draws` reporta renders reales.
4. `tools/bench-arbitro.sh`: árbitro con presupuesto (bench + soak en una
   llamada, Xvfb :97 autogestionado con shim xkb) — exit 1 si se viola.
5. CI: `.github/workflows/bench.yml` (sintaxis + spec cdef + árbitro +
   soak SOAK_SCALE=10).

## Números DESPUÉS de K7 (mismo sandbox)

```
BENCH fase=A-idle         wall_ms=3003 iters=1   draws=0   timer_fires=1   cpu_per_iter_us=103.6..111.3
BENCH fase=B-timer10hz    wall_ms=2996 iters=30  draws=29  timer_fires=30  cpu_per_iter_us=165.3..183.0
BENCH fase=C-damage30hz   wall_ms=3000 iters=91  draws=90  timer_fires=91  cpu_per_iter_us=92.7..93.3
SOAK PASS=1 (fds 4->4, rss 6036->8704 KB)
SOAK_SCALE=10 PASS=1 (rss 5972->20156 KB; meseta: última fase +32 KB)
ARBITRO PASS=1
```

## Presupuesto vigente (DOO; violarlo = no se pushea)

| Métrica | Límite |
|---|---|
| A-idle renders | == 0 |
| A-idle iters | <= 50 |
| A-idle cpu/iter | <= 250 µs |
| B renders | 25..35 |
| B cpu/iter | <= 400 µs |
| C renders | 75..105 |
| C cpu/iter | <= 400 µs |
| soak PASS | 1 |
| soak fds neta | <= +2 |
| soak RSS neta | <= 2048 + 1536·SOAK_SCALE KB (SCALE=1: 3.5 MB; SCALE=10: 17.4 MB) |
| soak RSS meseta | última fase <= +2048 KB (el churn crea el working set y hace meseta; la cola no crece) |

Cómo correrlo: `tools/bench-arbitro.sh` (o `SOAK_SCALE=10
tools/bench-arbitro.sh --soak-only` para sesión larga). Toda unidad de
motor cita bench antes/después contra esta tabla.
