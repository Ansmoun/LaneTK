# ROADMAP del ecosistema Lane

Diagnóstico del owner: el toolkit es ligero y con potencial, pero el entorno se
siente como componentes sueltos: no hay gestor de ventanas intercambiable, la
configuración está dispersa, la barra es fea, faltan widgets flotantes y no se
puede personalizar sin programar. Raíz común de casi todo: **no existe una capa
declarativa de configuración/tema**; cada widget y cada estilo está cableado a
mano en código Lua.

## Fase 1 — Configuración unificada (el pegamento que falta)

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

1 → 2 → 3 (la config unificada es prerrequisito del resto; el tema da el
mayor cambio visual; los popups/notificaciones dan el mayor cambio de
sensación). La fase 4 puede avanzar en paralelo porque es más análisis que
código nuevo.
