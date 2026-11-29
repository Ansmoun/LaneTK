# ROADMAP del ecosistema Lane

Diagnóstico del owner: el toolkit es ligero y con potencial, pero el entorno se
siente como componentes sueltos: no hay gestor de ventanas intercambiable, la
configuración está dispersa, la barra es fea, faltan widgets flotantes y no se
puede personalizar sin programar. Raíz común de casi todo: **no existe una capa
declarativa de configuración/tema**; cada widget y cada estilo está cableado a
mano en código Lua.

## Fase 1 — Configuración unificada (el pegamento que falta)

### Auditoría de la app actual (Lane `src/tabs/config.lua`, 699 líneas)

Estado real por sección, tras leer el código completo:

| Sección | Estado real |
|---|---|
| Paleta | **Funciona** (única útil): dropdown con preview, aplica en caliente via `lib.theme.reload_in_place` |
| Barra | Radio de 9 estilos, pero solo cambia SEPARADORES: aplica con `os.execute("echo 'style X' > /tmp/lane-bar.cmd")` (IPC por archivo en /tmp) y reescribiendo `layout.lua` con regex (`gsub`) — frágil |
| Wallpaper | TextInput de ruta + botón "Examinar" que abre `xdg-open` del directorio (no hay file picker); aplica con `pkill` + `setsid nohup`; ruta default HARDCODEADA a un jpg concreto |
| Animaciones | Funciona (6 controles) pero **sin ScrollView** → se superpone (la queja del owner). CERO uso de ScrollView en toda la app |
| Launcher | Placeholder: dice "pendiente" |
| Atajos | Placeholder: botón que abre `sxhkdrc` en editor externo. No hay editor de atajos |
| Sistema | Botones con `os.execute`: pkill del launcher, `bspc quit` (¡acoplamiento duro a bspwm!), loginctl reboot, y un botón "Abrir /tmp" |

Problemas estructurales confirmados:
- 5 `os.execute` como mecanismo de configuración (IPC por archivos en /tmp).
- Rutas hardcodeadas: `/opt/lane`, `~/proyectos/lane`, `/tmp/lane-bar.cmd`, jpg de wallpaper.
- Sin ScrollView, sin spinner (números en TextInput), toggles que son botones "Activado/Desactivado".
- Ventana fija 700x620, sin búsqueda, sin feedback de qué guarda y qué no.
- La única config compartida real que usa `lib.data.config` es paleta, wallpaper_mode y las banderas de animación.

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
