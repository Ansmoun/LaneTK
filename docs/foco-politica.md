# Política de foco de ventana (LaneTK)

Estado: vigente desde la Unidad 5. Implementada en `src/lib/window.lua`
(`set_input_focus`, `_handle_take_focus`, `_ewmh_wm_present`).

## Principios

1. **El WM manda.** Para ventanas top-level, LaneTK nunca fuerza el foco
   con `SetInputFocus` cuando hay un gestor de ventanas EWMH presente:
   pide la activación con un client message `_NET_ACTIVE_WINDOW`
   (`source = 1`, aplicación). El WM decide si honra el pedido
   (anti-robo-de-foco, focus stealing prevention).
2. **Determinismo sin WM.** Si no hay WM EWMH (rootless, tests bajo Xvfb,
   sesión `--no-wm`), el fallback es `SetInputFocus` directo sobre la
   ventana. La detección se hace una vez por ventana leyendo
   `_NET_SUPPORTING_WM_CHECK` en el root y se cachea (`_ewmh_mode`).
3. **Las ventanas hijas no hablan con el WM.** Un child window
   (`kind = "child"` con `parent_window`) enfoca con `SetInputFocus`
   directo: el servidor X lo aplica sin intermediarios.
4. **dock y desktop jamás toman foco.** `set_input_focus()` es no-op para
   `kind = "dock"` y `kind = "desktop"`. No son error, solo no-op
   silencioso.
5. **ICCMC: WM_TAKE_FOCUS.** Las ventanas top-level enfocables anuncian
   `WM_TAKE_FOCUS` en `WM_PROTOCOLS` junto a `WM_DELETE_WINDOW`. Cuando el
   WM entrega el foco por ese protocolo, el cliente responde enfocándose
   a sí misma con revert-to Parent. Las ventanas no enfocables no
   anuncian el protocolo (el WM no les enviará el mensaje).

## Tabla de comportamiento

| Kind            | override-redirect | WM_PROTOCOLS          | set_input_focus()                  |
|-----------------|-------------------|-----------------------|------------------------------------|
| normal          | no                | DELETE + TAKE_FOCUS   | `_NET_ACTIVE_WINDOW` o fallback    |
| dialog          | no                | DELETE + TAKE_FOCUS   | `_NET_ACTIVE_WINDOW` o fallback    |
| transient       | no                | DELETE + TAKE_FOCUS   | `_NET_ACTIVE_WINDOW` o fallback    |
| menu            | sí                | DELETE                | no-op (no enfocable)               |
| dock            | no                | DELETE                | no-op (no enfocable)               |
| desktop         | sí                | DELETE                | no-op (no enfocable)               |
| child           | sí (ventana hija) | DELETE                | `SetInputFocus` directo            |

## Eventos de foco

La máscara de eventos por defecto incluye `FocusChange`, así que los
hooks `opts.on_focus_in` / `opts.on_focus_out` reciben `FocusIn` /
`FocusOut` reales del servidor X. Antes de la Unidad 5 la máscara no
incluía `FocusChange` y estos hooks no se disparaban nunca.

## Al cerrar ventanas

- **child**: devuelve el foco a su `parent_window` (vía la misma política
  de arriba: el padre, si es top-level con WM, pide activación EWMH).
- **top-level**: restaura el foco capturado en `_prev_focus` (solo si
  pidió foco en algún momento) o hace fallback a `RevertToParent`
  (`set_input_focus_revert`).

## Qué NO hacer (reglas para contribuidores)

- No llamar `xcb.set_input_focus` directamente desde widgets o código de
  aplicación: usar siempre `Window:set_input_focus()`.
- No usar XTEST ni grabs de teclado para "conseguir" foco.
- No añadir más ventanas override-redirect enfocables: el foco de una
  ventana override-redirect no pasa por el WM y rompe la política.
- Diálogos modales: usar `kind = "transient"` con `parent_window` (ya
  marca `WM_TRANSIENT_FOR`); el foco inicial se pide al mapear por la
  vía normal.

## Cómo probarlo (determinista, sin XTEST)

`tools/test-foco.lua` verifica, bajo Xvfb:
1. Sin WM: el fallback directo deja el foco en la ventana
   (`get_input_focus`).
2. La propiedad `WM_PROTOCOLS` de una top-level contiene
   `WM_TAKE_FOCUS`; la de un dock no.
3. `set_input_focus()` en un dock es no-op (el foco no cambia).
4. Un `WM_TAKE_FOCUS` sintetizado (enviado con `send_event` a la
   ventana, igual que lo haría el WM) enfoca la ventana.
5. Con un WM EWMH real (opcional): tras `set_input_focus()`, la propiedad
   `_NET_ACTIVE_WINDOW` del root apunta a la ventana.
