-- TextPopup: ventana flotante one-shot con titulo, KV de metadata
-- y un cuerpo de texto scrolleable. Se cierra con Esc, click fuera,
-- o click en el boton cerrar.
--
-- Uso:
--   W.TextPopup.show(srv, parent_win, theme, {
--       title = "AndroidRuntime",
--       width = 640, height = 480,
--       meta  = { { "Nivel", "E" }, { "PID", "12345" } },
--       body  = "FATAL EXCEPTION: main\n\tat Foo.bar(Foo.java:42)...",
--   })

local Window = require("lib.window")
local Server = require("lib.server")
local Area   = require("lib.area")
local Group  = require("lib.widgets.group")
local KV     = require("lib.widgets.kv")
local Header = require("lib.widgets.header")
local ScrollView = require("lib.widgets.scrollview")
local ScrollBar  = require("lib.widgets.scrollbar")
local ScrollLink = require("lib.widgets.scrolllink")
local Text   = require("lib.widgets.text")
local cairo  = require("lib.cairo")
local pango  = require("lib.pango")
local xcb    = require("lib.xcb")

local M = {}

-- ── cuerpo scrolleable ──────────────────────────────────────────
-- Una fila por linea. Wrap horizontal NO: cada linea se trunca al
-- ancho disponible y el usuario puede abrir el popup mas grande.
-- (Wrap real requeriria row_h variable, que ScrollView no soporta.)
-- Pre-envuelve una linea larga en pedazos que caben al ancho
-- dado (en px). Usa pango.measure por fragmento. Simple greedy:
-- busca el ultimo espacio antes de exceder max_w. Si no hay
-- espacio (URL o stack frame), corta duro.
local function wrap_line(text, max_w, font)
    if not text or text == "" then return { "" } end
    local out = {}
    local rest = text
    while true do
        local tw = pango.measure(rest, font)
        if tw <= max_w then
            out[#out + 1] = rest
            break
        end
        -- Buscar el ultimo espacio que deje el prefix <= max_w.
        local cut = nil
        local lo, hi = 1, #rest
        -- Binary search sobre el punto de corte.
        while lo <= hi do
            local mid = math.floor((lo + hi) / 2)
            local w = pango.measure(rest:sub(1, mid), font)
            if w <= max_w then
                cut = mid
                lo = mid + 1
            else
                hi = mid - 1
            end
        end
        if not cut or cut < 1 then
            cut = 1  -- caracter unico mas ancho que max_w
        end
        -- Retroceder hasta el ultimo espacio (si hay).
        local space = rest:sub(1, cut):match("^.*()%s")
        if space and space > 1 then
            out[#out + 1] = rest:sub(1, space - 1)
            rest = rest:sub(space + 1)
        else
            out[#out + 1] = rest:sub(1, cut)
            rest = rest:sub(cut + 1)
        end
        if rest == "" then break end
    end
    return out
end

local function make_body(theme, text, avail_w)
    local font = "DejaVu Sans Mono 10"
    -- avail_w es el ancho disponible menos padding (8 px cada lado).
    local inner_w = math.max(80, (avail_w or 600) - 20)

    local lines = {}
    for raw in (text or ""):gmatch("([^\n]*)\n?") do
        local wrapped = wrap_line(raw, inner_w, font)
        for _, w in ipairs(wrapped) do
            lines[#lines + 1] = { line = w }
        end
    end
    if #lines == 0 then lines[1] = { line = "" } end

    local function draw_row(cr, item, idx, y, row_h, width, hover)
        local line = item.line or ""
        local fg = { theme.fg_rgb[1], theme.fg_rgb[2], theme.fg_rgb[3] }
        local color = fg
        -- Lineas con "at " o excepciones en rojo tenue, para que el
        -- ojo las encuentre rapido.
        if line:find("FATAL EXCEPTION", 1, true)
           or line:find("beginning of crash", 1, true) then
            color = theme.urgent_rgb or fg
        elseif line:match("^%s+at%s+") then
            color = { theme.urgent_rgb[1] * 0.85,
                      theme.urgent_rgb[2] * 0.85,
                      theme.urgent_rgb[3] * 0.85 }
        end
        pango.draw_text(cr, 8, y + 2, line, "DejaVu Sans Mono 10",
            { r = color[1], g = color[2], b = color[3] })
    end

    local list = ScrollView.new {
        row_height = 18,
        items      = lines,
        min_height = 200,
        draw_row   = draw_row,
    }
    local sb = ScrollBar.new {
        orientation = "vertical",
        width = 14, thickness = 4, handle_r = 6,
        step = 54,
        color_handle = theme.accent,
        color_track  = theme.separator,
    }
    ScrollLink.link(list, sb)

    return Group.new {
        orientation = "horizontal", spacing = 0,
        children = {
            { widget = list, weight = 1 },
            { widget = sb,   weight = 0 },
        },
    }
end

-- ── show ────────────────────────────────────────────────────────
-- One-shot. Crea la Window, la puebla y devuelve un handle con
-- :close() por si el consumidor quiere cerrarla programaticamente.
function M.show(srv, parent_win, theme, opts)
    opts = opts or {}
    local W = opts.width  or 720
    local H = opts.height or 480

    -- Posicion: centrado sobre la ventana padre si esta; si no,
    -- centrado en el monitor del cursor.
    local px, py = 0, 0
    if parent_win then
        px = parent_win.x + math.floor((parent_win.width  - W) / 2)
        py = parent_win.y + math.floor((parent_win.height - H) / 2)
    else
        local cx, cy = xcb.query_pointer(srv.conn)
        if cx then px = cx - math.floor(W / 2) end
        if cy then py = cy - math.floor(H / 2) end
    end

    local title_txt = opts.title or "Detalle"

    local header = Header.new {
        text = title_txt, font = "DejaVu Sans Bold 13",
        color = { theme.accent_rgb[1], theme.accent_rgb[2], theme.accent_rgb[3] },
        align = "left", valign = "center",
    }

    -- Botones de accion al lado derecho del titulo. Cada uno cierra
    -- el popup y ejecuta su on_click.
    local header_row
    if opts.actions and #opts.actions > 0 then
        local btn_children = {
            { widget = header, weight = 1 },
        }
        for _, a in ipairs(opts.actions) do
            local btn
            btn = require("lib.widgets.button").new {
                text = a.label,
                font = "DejaVu Sans 10",
                flat = true,
                padding_x = 10, padding_y = 4, corner_radius = 5,
                color_hover = theme.bg_focus_rgb,
                color_text  = theme.fg_rgb,
                on_click    = function()
                    -- Cierra el popup primero, luego la accion.
                    if a.on_click then a.on_click() end
                end,
            }
            btn_children[#btn_children + 1] = { widget = btn, weight = 0 }
        end
        header_row = Group.new {
            orientation = "horizontal", spacing = 8,
            children = btn_children,
        }
    else
        header_row = header
    end

    local children = { { widget = header_row, weight = 0 } }

    -- Meta (KV) si hay.
    if opts.meta and #opts.meta > 0 then
        local rows = {}
        for i, m in ipairs(opts.meta) do
            rows[i] = { id = "k" .. i, label = tostring(m[1]) }
        end
        local kv = KV.new {
            rows = rows,
            key_width = 100, row_height = 18, row_spacing = 2,
            key_font   = "DejaVu Sans 10",
            value_font = "DejaVu Sans Mono 10",
            key_color   = { theme.muted_rgb[1], theme.muted_rgb[2], theme.muted_rgb[3] },
            value_color = { theme.fg_rgb[1],    theme.fg_rgb[2],    theme.fg_rgb[3]    },
            value_align = "left",
        }
        for i, m in ipairs(opts.meta) do
            kv:set("k" .. i, tostring(m[2] or "—"))
        end
        children[#children + 1] = { widget = kv, weight = 0 }
    end

    -- Separador fino.
    children[#children + 1] = { widget = Text.new {
        text = "", font = "DejaVu Sans 1", min_height = 6,
        r = theme.separator_rgb[1], g = theme.separator_rgb[2], b = theme.separator_rgb[3],
    }, weight = 0 }

    -- Ancho disponible para wrap: restamos padding de la ventana
    -- (14*2) y ancho del scrollbar (14) mas un margen de seguridad
    -- para el padding interno del ScrollView.
    local avail = W - 28 - 14 - 20
    children[#children + 1] = {
        widget = make_body(theme, opts.body or "", avail),
        weight = 1,
    }

    local root = Group.new {
        orientation = "vertical", spacing = 8, padding = 14,
        children = children,
    }

    local win
    local closed = false
    local interceptor_ref = nil

    local function close()
        if closed then return end
        closed = true
        -- Desinstalar el interceptor del padre. Sin esto, si se
        -- abre otro popup el original sigue activo y captura clicks
        -- que no son suyos.
        if parent_win and interceptor_ref
           and parent_win._click_interceptor == interceptor_ref then
            parent_win._click_interceptor = nil
        end
        interceptor_ref = nil
        if win then
            win:close("textpopup")
        end
    end

    -- Interceptor que se instala en la VENTANA PADRE. Los clicks
    -- sobre la ventana padre son, por definicion, clicks fuera del
    -- popup: el popup tiene su propia Window con grab implicito. Al
    -- cerrar por este camino no hace falta detectar coordenadas.
    interceptor_ref = function()
        close()
        return true  -- consumir: que el click no siga al widget de abajo
    end

    win = Window.new(srv, {
        kind = "menu",
        width = W, height = H,
        x = px, y = py,
        title = title_txt,
        -- Esc NO cierra (el usuario pierde el popup y la app
        -- entera se cierra con Esc global). Solo cierra con click
        -- fuera del area. q tampoco cierra.
        disable_q_close = true,
        on_draw = function(cr, cw, ch)
            cairo.set_rgb(cr, theme.bg_rgb[1], theme.bg_rgb[2], theme.bg_rgb[3])
            cairo.rectangle(cr, 0, 0, cw, ch)
            cairo.fill(cr)
        end,
        on_key = function(_key)
            -- Consumir TODO. Sin esto, el Esc cae en la cadena
            -- global de la app y la cierra.
            return true
        end,
        on_close = function()
            -- Limpiar el interceptor si la ventana se cierra por
            -- otra via (WM_DELETE, etc.).
            closed = true
            if parent_win and interceptor_ref
               and parent_win._click_interceptor == interceptor_ref then
                parent_win._click_interceptor = nil
            end
        end,
    })

    win:set_root(root)

    -- Instalar el interceptor en el padre. Cuando el usuario
    -- clickee la ventana padre, el click se consume y el popup se
    -- cierra. Los clicks DENTRO del popup van a la ventana del
    -- popup, no a la padre, asi que no lo disparan.
    if parent_win then
        parent_win._click_interceptor = interceptor_ref
    end

    return {
        window = win,
        close  = close,
    }
end

return M
