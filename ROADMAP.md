# ROADMAP del ecosistema Lane

Diagnóstico del owner: el toolkit es ligero y con potencial, pero el entorno se
siente como componentes sueltos: no hay gestor de ventanas intercambiable, la
configuración está dispersa, la barra es fea, faltan widgets flotantes y no se
puede personalizar sin programar. Raíz común de casi todo: **no existe una capa
declarativa de configuración/tema**; cada widget y cada estilo está cableado a
mano en código Lua.

## Fase 1 — Contrato de configuración + rediseño de lane-bar

ORDEN CORREGIDO tras revisión del owner: la UI de configuración va AL FINAL.
El schema de config debe modelar la barra NUEVA, no la vieja; hacer la UI
primero sería escribir un schema para una barra que va a dejar de existir.

1. **`lib.config` (solo el mecanismo)**: carga, defaults, guardado,
   hot-reload por inotify. Pequeño y agnóstico: no sabe nada de la barra.
2. **Rediseño de lane-bar (el trabajo grande)**: barra modular declarativa —
   módulos (taskbar, workspaces, tray, reloj, volumen, etc.) que LEEN config,
   sin valores cableados. Definir aquí el schema real: `bar` (posición,
   grosor, gap, módulos y su orden, skins), `keys`, `apps`.
   Los skins reales de barra (no solo separadores como hoy) nacen aquí.
3. Apps satélite migran a la misma config (dejan de tener valores sueltos).
4. **lane-control (UI de configuración) AL FINAL**: solo renderiza/edita el
   schema ya estable. Con ScrollView, controles reales (spinner, toggle,
   color picker) y sin un solo `os.execute` (la app actual son shell hacks:
   echo a /tmp/lane-bar.cmd, pkill, regex sobre layout.lua — nada que
   rescatar salvo la sección Paleta, que demuestra que el hot-reload
   de temas ya funciona).

1. Un solo formato de config en `~/.config/lane/` (`config.lua` o similar):
   secciones `theme`, `bar`, `keys`, `apps`, `session`.
2. `lib.config` en LaneTK: carga con defaults, validación y **hot-reload por
   inotify** (ya existe la infraestructura de watchers en lane-files).
3. Las apps satélite dejan de tener configs dispersas: todas leen
   `~/.config/lane/`. Con esto "todo el entorno" pasa a estar enlazado.
4. **lane-control** (app de configuración, en LaneTK widgets): tabs Tema /
   Barra / Teclado / Pantalla. Sliders, color pickers y listas — todo widget
   existente, nada nuevo que inventar.

## Fase 2 — Tema y estética de la barra

1. Sistema de **tokens de tema** en vez de colores sueltos: `accent`, `bg`,
   `fg`, `surface`, `border`, `radius`, `spacing`, `opacity`, sombra.
2. **Presets de tema** (oscuro actual, claro, y 2–3 alternativos) seleccionables
   desde lane-control, sin tocar código.
3. Barra modular con plantillas declarativas: posición, grosor, gap, margen,
   separadores, esquinas redondeadas, transparencia (ARGB visual + XShape, ya
   existe xshape_anim).
4. Módulos de barra de calidad: taskbar con iconos, workspace pills, bandeja
   de notificaciones, popups de volumen/brillo/calendario.

## Fase 3 — Widgets flotantes

1. Ya existe `popover.lua`, `textpopup.lua`, `tabstrip.lua` (trabajo del
   owner): construir encima, no empezar de cero.
2. **Daemon de notificaciones** (spec XDG Notifications) con burbujas
   flotantes — el mayor impacto visual por esfuerzo.
3. Tooltips y menús contextuales con sombra y animación (anim.lua ya existe).
4. Galería de widgets flotantes reutilizables documentada en `api.md`.

## Fase 4 — Agnosticismo de WM

1. Definir capas duras: **LaneTK (toolkit) → apps (bar, files, terminal) →
   sesión**. La barra no debe asumir NADA del WM: solo EWMH
   (`_NET_NUMBER_OF_DESKTOPS`, `_NET_CLIENT_LIST`, struts).
2. **lane-session**: script que levanta la sesión con el WM que se le pase
   (i3, openbox, labwc o el propio). Los repos Lane/Lefty ya documentan la
   sesión; convertir esa doc en código ejecutable.
3. Auditar lane-bar y quitar todo acoplamiento al WM propio (grep de
   properties de ventana que no sean EWMH).
4. Recién entonces, decidir si el WM propio merece desarrollarse — con la
   sesión abierta, Lane funciona igual con cualquiera.

## Fase 5 — Personalización sin programar

1. **DSL declarativo para módulos de barra** (estilo waybar/eww): el usuario
   define qué módulos, en qué orden, con qué formato — sin escribir Lua.
2. Hot-reload total: cambiar config → la barra/escritorio se reconfigura en
   vivo.
3. Documentación de "recetas": ejemplos copiables de barras y temas.

## Prioridad sugerida

Fase 1 (mecanismo → barra modular → UI al final) → 2 (tema) → 3 (popups) →
5 (DSL) → 4 (sesión, en paralelo porque es más análisis que código).
La barra modular de la fase 1 es prerrequisito del DSL de la fase 5 y del
tema de la fase 2: el schema que salga de ahí alimenta todo lo demás.
