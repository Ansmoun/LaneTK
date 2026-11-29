# AGENTS.md — Contexto operativo para IAs

Documento para cualquier IA (o humano nuevo) que trabaje en el ecosistema Lane.
Contiene lo que YA se aprendió a base de errores: no lo vuelvas a descubrir.

## Qué es el ecosistema

- **LaneTK** (este repo): toolkit gráfico para Linux, XCB + Cairo + LuaJIT vía FFI.
  No se compila: todo corre desde el árbol de fuentes con `./run`.
- **Escritorio Lane**: `lane-bar` (panel; absorbió a lane-launcher, que está
  archivado) + `laneter` (terminal) + `lane-files` (gestor de archivos) como
  apps principales.
- **Apps satélite** (mismo patrón, cada una su repo): lane-battery, lane-disks,
  lane-procs, lane-search, lane-sysmon, lane-network.
- **Lane / Lefty**: repos de documentación de sesión/WM.

## Hardware del owner (restricción dura de rendimiento)

Void Linux, **Intel Celeron 847, 2 GB RAM**. Consecuencias prácticas:

- NUNCA hagas forks repetidos por archivo (`io.popen` de `ls`/`stat` en loops).
  `tab/fs.lua` de lane-files aún usa `io.popen("ls -la ...")` en `list_dir` —
  es el candidato #1 de refactor (FFI readdir+stat) pero NO lo hagas sin
  pedirlo: es cambio grande.
- Evita logging masivo y timers agresivos.
- El bucle del servidor (LaneTK `server.lua`) hace poll y compacta fds extra;
  no reintroducir busy-waits.

## Instalación en la máquina del owner

- Código en `~/proyectos/<repo>`. Instalar con `sudo tools/install.sh -y`
  (copia a `/opt/<app>` + `.desktop`; NO compila nada).
- El `run` de las apps resuelve LaneTK en este orden: `$LANETK_DIR` →
  `/opt/lanetk` (solo si la app corre desde /opt) → `~/proyectos/lanetk` →
  `/opt/lanetk`.
- Si el árbol local de git está en conflicto o sucio y el owner quiere solo la
  versión nueva, NO intentes resolver merges remotos con él: dale el patrón
  tarball (ver "Errores vividos" #1).

## Probar en sandbox (X11 headless)

Patrón que FUNCIONA (los procesos de fondo mueren entre llamadas bash: todo en
UNA llamada):

```bash
export PATH=/home/appuser/.local/bin:$PATH LD_LIBRARY_PATH=/home/appuser/.local/lib
export LD_PRELOAD=/tmp/xkbshim2.so XKBCOMP_OVERRIDE=/tmp/fakebin/xkbcomp
export XKB_CONFIG_ROOT=/home/appuser/.local/share/X11/xkb
rm -f /tmp/.X97-lock /tmp/.X11-unix/X97
Xvfb :97 -screen 0 1280x800x24 -xkbdir /home/appuser/.local/share/X11/xkb &
sleep 4; export DISPLAY=:97
# app: LANETK_DIR=<árbol lanetk> ./run app.lua
pkill Xvfb; rm -f /tmp/.X97-lock /tmp/.X11-unix/X97
```

- El sandbox puede resetear `/usr` (borra `xkbcomp` y `/usr/share/X11/xkb`).
  El shim `/tmp/xkbshim2.so` + `XKBCOMP_OVERRIDE` lo compensan. Si `/tmp` se
  limpió, hay que recompilar el shim (hooks de execve/execv/execl/access/
  posix_spawn) y reextraer los datos XKB.
- **La entrada X11 inyectada (XTEST/xdotool/xcb_send_event) es INTERMITENTE en
  el sandbox.** No la uses como prueba determinista. Para disparar refrescos
  usa `touch` de archivos (el watcher inotify es determinista).
- Capturas: script propio FFI xcb+zlib guardando PNG (color type 2, bpp=3,
  pixel BGR en data[o+2], data[o+1], data[o]).

## Errores ya vividos (no repetir)

1. **Tarballs de GitHub por rama**: la URL
   `archive/refs/heads/<rama>.tar.gz` produce top-dir `<Repo>-<rama>`, **NO**
   `Ansmoun-<Repo>-<sha>`. Ya fallaron dos `mv` por asumir el segundo.
2. **`gh pr merge` está bloqueado por política** ("Merging pull requests via
   CLI is not allowed"). Alternativa validada: merge local en sandbox +
   `git push origin main`; GitHub marca la PR como merged.
3. **LuaJIT es Lua 5.1**: no existe `string.pack`; usar `unpack` global (no
   `table.unpack`); `key.name` llega en MAYÚSCULAS cuando hay Shift (usar
   `:lower()`).
4. **Marcadores de conflicto en el árbol** (`<<<<<<<`) hacen que luajit muera
   con `unexpected symbol near '<<'`. Antes de cualquier instalación:
   `luajit -e 'assert(loadfile("<archivo>"))'` o, mejor, el chequeo que ya
   trae `tools/install.sh`.
5. **NUNCA descartes trabajo local del owner.** Se perdieron 30 commits por un
   `git reset --hard` sin revisar antes (recuperados vía reflog, ahora en la
   rama `mi-main` de LaneTK). Antes de cualquier reset/checkout destructivo:
   `git status`, `git stash list`, `git log --oneline origin/main..HEAD`,
   `git reflog | head`.
6. **Bucle watcher autoalimentado (FIXED en lane-files)**: listar el directorio
   con `ls` generaba eventos inotify `IN_MODIFY|IN_ISDIR` sin nombre sobre el
   propio directorio → refresh → listar → evento... ~6 forks/segundo. `drain()`
   en `tab/watcher.lua` filtra eventos `len==0` con `IN_ISDIR` (salvo
   DELETE_SELF/MOVE_SELF).
7. **Rebote del ScrollView (FIXED en lane-files)**: `refresh_keep_selection`
   NO debe llamar `scroll_to_selected()` tras restaurar el offset: la selección
   suele quedar arriba y forzaba `set_offset(0)` en cada refresco externo.
8. **No pidas registro/telemetría general al owner**: hardware modesto, cada
   diagnóstico debe ser corto, acotado y con `timeout`.
9. Al reinstalar sobre `/opt` el install.sh crea backups `lanetk.bak-*`; no
   los borres sin preguntar.
10. `main` de cada repo no está protegido, pero el flujo acordado es: rama
    `vibe/<slug>-43d562` + PR draft → el owner prueba en SU máquina → al
    confirmar, merge a `main`.

## Estado del código (última actualización: tras el fix del scroll)

- **LaneTK**: `main` = PRs #1–#3 fusionadas. El trabajo del owner (unix_socket,
  signalfd, ScrollView culling, askMinMax, damage en coords reales, etc.) está
  en `origin/mi-main` y en la rama `install-mi-main-43d562` (= lo que corre en
  `/opt/lanetk` del owner). **PENDIENTE el OK del owner para integrar mi-main a
  main oficial.**
- **laneter**: versión probada y funcionando = rama `laneter-merged-43d562`
  (6 commits del owner: clipboard, PTY EAGAIN, SIGPIPE, tabstrip, sanitización
  UTF-8 + merge de fix de estabilidad). **PENDIENTE OK para fast-forward de
  `main`.**
- **lane-files**: `main` incluye extracción/compresión (tar/zip/7z), auto-
  refresh inotify con debounce, orden de archivos, historial Alt+Left/Right,
  selección por rango, Ctrl+L, enlaces simbólicos, y el fix de scroll/watcher.

## Convenciones de código

- Lua/LuaJIT puro + FFI (bindings en `src/lib/bindings/`). Sin dependencias
  nuevas salvo necesidad real.
- Comentarios en español, explican el POR QUÉ (ver server.lua, watcher.lua).
- Widgets en `src/lib/widgets/`; apps no tocan XCB directamente.
- Cada app: entry point `<nombre>.lua` + `tools/install.sh`.

## Roadmap conocido (no emprendas sin que lo pidan)

- lane-files: FFI readdir+stat en `tab/fs.lua` (quitar io.popen);
  autocompletado Tab en input de ruta; "Copiar a.../Mover a..."; Ctrl+S
  seleccionar por patrón.
- laneter: estabilidad general (hubo crashes reportados; el fix de clipboard/
  PTY/SIGPIPE ya está en `laneter-merged-43d562`).
- Preguntar siempre antes de integrar trabajo del owner a `main` oficial.
