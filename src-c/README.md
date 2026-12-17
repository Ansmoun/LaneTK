# LaneTK — port a C (`src-c/`)

Port del toolkit a C11 puro (decisión admin 2026-12-17). El Lua queda
congelado; el código C vive aquí in-place, el nombre del proyecto no cambia.

## Libs

- `liblaneutil` — log (stderr, nivel por `LANE_LOG`), arena allocator
  (por frame/petición, fail-soft OOM), strbuf, pathbuf, fd helpers.
- `liblaneipc` — IPC por sockets unix SOCK_SEQPACKET (framing del kernel,
  sin systemd: Void Linux). Tope 1 MiB por mensaje, timeouts en todo.
- `lane/loop` — loop de eventos `poll(2)` propio (reemplaza la main loop
  de glib): fds + timers monotónicos.
- `lane/xwin` — base XCB: conexión con chequeo de error no fatal, ventana
  con eventos de estructura/exposición.

## Verificación

- `-std=c11 -Wall -Wextra -Werror -fanalyzer` — warning = fallo.
- ASan+UBSan en toda la suite; leak-clean.
- `make test` — 4 binarios: util, ipc, loop, xwin (este último bajo
  `xvfb-run` si está disponible; si no, SKIP elegante).

## Build

    make -C src-c all
    make -C src-c test
    make -C src-c clean
