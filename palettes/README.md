# Catálogo de paletas (LaneTK)

Origen de la paleta activa (ver `src/lib/theme.lua`):

1. `LANETK_PALETTE` (ruta absoluta o nombre)
2. `theme.palette` en `~/.config/lane/config.lua`
3. Legado `~/.config/lane/palette` (una línea)
4. Default: `gruvbox-warm`

| Paleta | bg | fg | accent |
|--------|----|----|--------|
| `ayu` | `#0b0e14` | `#bfbdb6` | `#e6b450` |
| `catppuccin` | `#1e1e2e` | `#cdd6f4` | `#cba6f7` |
| `dracula` | `#282a36` | `#f8f8f2` | `#bd93f9` |
| `everforest` | `#2d353b` | `#d3c6aa` | `#a7c080` |
| `gruvbox-earth` | `#1d2021` | `#ebdbb2` | `#b57614` |
| `gruvbox-frost` | `#1d2021` | `#ebdbb2` | `#83a598` |
| `gruvbox-rainbow` | `#1d2021` | `#ebdbb2` | `#d79921` |
| `gruvbox-warm` | `#1d2021` | `#ebdbb2` | `#d79921` |
| `gruvsoft` | `#32302f` | `#ebdbb2` | `#d79921` |
| `kanagawa` | `#1f1f28` | `#dcd7ba` | `#7e9cdb` |
| `nord` | `#2e3440` | `#d8dee9` | `#88c0d0` |
| `onedark` | `#282c34` | `#abb2bf` | `#61afef` |
| `rosepine` | `#191724` | `#e0def4` | `#c4a7e7` |
| `tokyonight` | `#1a1b26` | `#c0caf5` | `#7aa2f7` |

Consumidores: barra y launcher (lane-bar), lane-imageview, lane-video, lane-music, laneter (modo de color theme) y Lefty (hereda `theme.palette` si su lefty.conf no define `palette`).
