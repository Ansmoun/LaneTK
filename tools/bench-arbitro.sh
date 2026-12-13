#!/bin/bash
# bench-arbitro.sh — árbitro permanente de rendimiento y estabilidad (tarea K7).
#
# Ejecuta en UNA llamada: Xvfb :97 (si no hay DISPLAY) + bench-eventloop +
# soak, parsea las líneas BENCH/SOAK y aplica el PRESUPUESTO. Exit 0 = verde.
#
# Presupuesto (línea base 2026-12-13, sandbox y Celeron 847 del owner):
#   A-idle        iters <= 50 (debe quedar dormido en poll), renders == 0,
#                 cpu_per_iter_us <= 250
#   B-timer10hz   renders 25..35, cpu_per_iter_us <= 400
#   C-damage30hz  renders 75..105, cpu_per_iter_us <= 400
#   soak          PASS=1, sin fuga neta de fds (<= 2) ni de RSS (<= 4096 KB)
# Cualquier unidad que empeore estos números rompe el DOO: no se pushea.
#
# Uso:
#   tools/bench-arbitro.sh                # bench + soak, presupuesto duro
#   SOAK_SCALE=10 tools/bench-arbitro.sh  # sesión larga simulada
#   tools/bench-arbitro.sh --bench-only   # solo bench
#   tools/bench-arbitro.sh --soak-only    # solo soak
#
# Entorno: si DISPLAY ya está puesto, se usa tal cual. Si no, arranca Xvfb
# :97 con $X11ROOT (patrón NORMAS) o el Xvfb del sistema.
set -u
cd "$(dirname "$0")/.."

FALLOS=0
SALIDA="$(mktemp /tmp/bench-arbitro.XXXXXX)"
trap 'rm -f "$SALIDA"' EXIT

XVFB_BIN=""
if [ -x "${X11ROOT:-}/usr/bin/Xvfb" ] && [ -n "${X11ROOT:-}" ]; then
    XVFB_BIN="$X11ROOT/usr/bin/Xvfb"
elif command -v Xvfb >/dev/null 2>&1; then
    XVFB_BIN="$(command -v Xvfb)"
fi

limpiar_x() {
    if [ "${XPID:-}" != "" ]; then kill "$XPID" 2>/dev/null; fi
    rm -f /tmp/.X97-lock /tmp/.X11-unix/X97
}
trap 'limpiar_x' EXIT

if [ -n "${X11ROOT:-}" ]; then
    # Sandbox sin xkbcomp real: Xvfb ejecuta /usr/bin/xkbcomp hardcoded,
    # el shim LD_PRELOAD redirige ese exec a $XKBCOMP_OVERRIDE (NORMAS).
    if [ ! -f /tmp/xkbshim2.so ]; then
        SHIM_SRC="${XKBSHIM_SRC:-/workspace/github__Ansmoun__Central-/ordenes/open-aurum/legado/ia-read/src/xkbshim2.c}"
        if [ -f "$SHIM_SRC" ] && command -v cc >/dev/null 2>&1; then
            cc -shared -fPIC -O2 -o /tmp/xkbshim2.so "$SHIM_SRC" -ldl
        fi
    fi
    [ -f /tmp/xkbshim2.so ] && export LD_PRELOAD=/tmp/xkbshim2.so
    mkdir -p /tmp/fakebin
    printf '#!/bin/sh\nexit 0\n' > /tmp/fakebin/xkbcomp
    chmod +x /tmp/fakebin/xkbcomp
    export XKBCOMP_OVERRIDE=/tmp/fakebin/xkbcomp
fi

if [ -z "${DISPLAY:-}" ]; then
    [ -n "$XVFB_BIN" ] || { echo "ARBITRO FAIL=1 (sin DISPLAY ni Xvfb)"; exit 1; }
    rm -f /tmp/.X97-lock /tmp/.X11-unix/X97
    XKBARGS=""
    [ -d "${XKB_CONFIG_ROOT:-}" ] && XKBARGS="-xkbdir $XKB_CONFIG_ROOT"
    "$XVFB_BIN" :97 -screen 0 1280x800x24 $XKBARGS > /tmp/xvfb-arbitro.log 2>&1 &
    XPID=$!
    for i in 1 2 3 4 5 6 7 8 9 10; do
        [ -S /tmp/.X11-unix/X97 ] && break
        sleep 1
    done
    export DISPLAY=:97
fi
export LANETK_LOG=error

check() { # check <nombre> <rc-anterior> <detalle>
    if [ "$2" = "0" ]; then
        echo "  OK   $1 ($3)"
    else
        echo "  FAIL $1 ($3)"
        FALLOS=$((FALLOS+1))
    fi
}

SOLO="${1:-}"
if [ "$SOLO" != "--soak-only" ]; then
    echo "== bench-eventloop =="
    timeout 60 ./run examples/bench-eventloop.lua 2>&1 | tee "$SALIDA.bench" | grep BENCH
    declare -A V
    FASE=""
    while IFS= read -r l; do
        for kv in $l; do
            case "$kv" in
                fase=*) FASE="${kv#fase=}";;
                *=*)    k="${kv%%=*}"; v="${kv#*=}"; V["${FASE}_$k"]="$v";;
            esac
        done
    done < "$SALIDA.bench"

    [ -n "${V[A-idle_wall_ms]:-}" ] && [ -n "${V[B-timer10hz_wall_ms]:-}" ] \
        && [ -n "${V[C-damage30hz_wall_ms]:-}" ] \
        || { echo "ARBITRO FAIL=1 (bench sin fases; salida cruda:)"; tail -20 "$SALIDA.bench"
             [ -f /tmp/xvfb-arbitro.log ] && { echo "-- xvfb --"; tail -10 /tmp/xvfb-arbitro.log; }
             exit 1; }

    echo "-- presupuesto --"
    [ "${V[A-idle_draws]}" = "0" ]; check "A-idle renders = 0" "$?" "draws=${V[A-idle_draws]}"
    [ "${V[A-idle_iters]}" -le 50 ] 2>/dev/null; check "A-idle iters <= 50" "$?" "iters=${V[A-idle_iters]}"
    awk -v v="${V[A-idle_cpu_per_iter_us]}" 'BEGIN{exit !(v<=250)}'; check "A-idle cpu/iter <= 250us" "$?" "${V[A-idle_cpu_per_iter_us]}us"
    awk -v v="${V[B-timer10hz_draws]}" 'BEGIN{exit !(v>=25 && v<=35)}'; check "B renders 25..35" "$?" "draws=${V[B-timer10hz_draws]}"
    awk -v v="${V[B-timer10hz_cpu_per_iter_us]}" 'BEGIN{exit !(v<=400)}'; check "B cpu/iter <= 400us" "$?" "${V[B-timer10hz_cpu_per_iter_us]}us"
    awk -v v="${V[C-damage30hz_draws]}" 'BEGIN{exit !(v>=75 && v<=105)}'; check "C renders 75..105" "$?" "draws=${V[C-damage30hz_draws]}"
    awk -v v="${V[C-damage30hz_cpu_per_iter_us]}" 'BEGIN{exit !(v<=400)}'; check "C cpu/iter <= 400us" "$?" "${V[C-damage30hz_cpu_per_iter_us]}us"
fi

if [ "$SOLO" != "--bench-only" ]; then
    echo "== soak (SOAK_SCALE=${SOAK_SCALE:-1}) =="
    timeout 300 ./run tools/soak.lua 2>&1 | tee "$SALIDA.soak" | grep SOAK
    PASS=$(grep -o 'SOAK PASS=[01]' "$SALIDA.soak" | tail -1 | cut -d= -f2)
    [ "$PASS" = "1" ]; check "soak PASS" "$?" "PASS=$PASS"
    # fuga neta: fds y rss de la última fase contra la primera; RSSPREV =
    # rss al inicio de la última fase (para el chequeo de meseta)
    read -r FDS0 RSS0 FDS1 RSS1 RSSPREV < <(awk '
        /SOAK fase=/ { n++; split($0, f, " "); fds=""; rss=""
            for (i in f) {
                if (f[i] ~ /^fds=/)    { split(f[i], a, "="); split(a[2], b, "->"); if (fds=="") fds0=b[1]; fds=b[2] }
                if (f[i] ~ /^rss_kb=/) { split(f[i], a, "="); split(a[2], b, "->"); if (rss=="") rss0=b[1]; rss=b[2] }
            }
            if (n==1) { F0=fds0; R0=rss0 } else { RP=rl0 } rl0=rss
            FL=fds; RL=rss
        }
        END { print F0, R0, FL, RL, RP }' "$SALIDA.soak")
    D=$((FDS1-FDS0)); DR=$((RSS1-RSS0))
    [ "$D" -le 2 ]; check "soak fds sin fuga neta" "$?" "fds $FDS0->$FDS1"
    # Presupuesto RSS escalado: el churn (30k timers en SCALE=10) crece el
    # working set del allocator hasta una meseta; lo que NO puede crecer es
    # la cola: la última fase debe quedar plana.
    MAXRSS=$((2048 + 1536 * ${SOAK_SCALE:-1}))
    [ "$DR" -le "$MAXRSS" ]; check "soak rss <= ${MAXRSS}KB" "$?" "rss $RSS0->$RSS1 KB"
    DRPLANO=$((RSS1-RSSPREV))
    [ "$DRPLANO" -le 2048 ]; check "soak rss meseta (última fase <=2MB)" "$?" "última fase +${DRPLANO}KB"
fi

if [ "$FALLOS" -eq 0 ]; then
    echo "ARBITRO PASS=1"
    exit 0
else
    echo "ARBITRO PASS=0 (fallos=$FALLOS)"
    exit 1
fi
