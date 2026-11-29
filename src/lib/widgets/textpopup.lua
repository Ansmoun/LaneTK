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
--       content = widget,           -- alternativa a body
--       anchor_rect = {x,y,w,h},    -- posicion exacta, ignora parent
--       actions = { { label=..., on_click=... } },
--   })
--
-- Siempre trae un boton "×" en el extremo derecho del header que
-- cierra el popup. Las actions (si las hay) van antes del ×.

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

    -- Posicion.
    --   Si opts.anchor_rect: usar tal cual (x, y, w, h absolutos).
    --   Si no: centrado en el monitor del cursor.
    local px, py = 0, 0
    if opts.anchor_rect then
        local a = opts.anchor_rect
        px, py = a.x or 0, a.y or 0
        if a.w then W = a.w end
        if a.h then H = a.h end
    else
        do
            local cx, cy = xcb.query_pointer(srv.conn)
            local scr_x, scr_y, scr_w, scr_h = 0, 0, 1024, 768
            local ok_screens, screens = pcall(require, "lib.screens")
            if ok_screens and screens and screens.list then
                for _, m in ipairs(screens.list()) do
                    if cx and cy
                       and cx >= m.x and cx < m.x + m.w
                       and cy >= m.y and cy < m.y + m.h then
                        scr_x, scr_y, scr_w, scr_h = m.x, m.y, m.w, m.h
                        break
                    end
                end
            end
            px = scr_x + math.floor((scr_w - W) / 2)
            py = scr_y + math.floor((scr_h - H) / 2)
        end
    end

    local title_txt = opts.title or "Detalle"

    local header = Header.new {
        text = title_txt, font = "DejaVu Sans Bold 13",
        color = { theme.accent_rgb[1], theme.accent_rgb[2], theme.accent_rgb[3] },
        align = "left", valign = "center",
    }

    -- Botones de accion al lado derecho del titulo. Cada uno cierra
    -- el popup y ejecuta su on_click. Al final siempre va un boton
    -- "×" que solo cierra.
    local header_row
    do
        local btn_children = { { widget = header, weight = 1 } }
        if opts.actions and #opts.actions > 0 then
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
                        if a.on_click then a.on_click() end
                    end,
                }
                btn_children[#btn_children + 1] = { widget = btn, weight = 0 }
            end
        end
        -- Botón cerrar "×". Se crea acá y su on_click se reemplaza
        -- abajo cuando la closure `close` exista.
        local btn_x
        btn_x = require("lib.widgets.button").new {
            text = "×",
            font = "DejaVu Sans Bold 14",
            flat = true,
            padding_x = 10, padding_y = 2, corner_radius = 5,
            color_hover = theme.urgent_rgb or { 0.6, 0.25, 0.25 },
            color_text  = theme.fg_rgb,
        }
        btn_children[#btn_children + 1] = { widget = btn_x, weight = 0 }
        header_row = Group.new {
            orientation = "horizontal", spacing = 6,
            children = btn_children,
        }
        -- Guardar para enganchar close después.
        -- (no se puede referenciar close acá porque todavia no existe)
        opts._btn_x_holder = opts._btn_x_holder or {}
        opts._btn_x_holder.btn_x = btn_x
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

    if opts.content then
        -- Widget arbitrario. Envolver en un ScrollView con
        -- ScrollBar siempre visible: el content puede ser mas alto
        -- que la ventana y sin scroll se recortaria.
        local ScrollView = require("lib.widgets.scrollview")
        local ScrollBar  = require("lib.widgets.scrollbar")
        local ScrollLink = require("lib.widgets.scrolllink")

        local _, ch = opts.content:askMinMax(0, 0, 0, 0)
        local sv = ScrollView.new {
            content   = opts.content,
            content_h = ch or 200,
        }
        local sb = ScrollBar.new {
            orientation = "vertical",
            width = 14, thickness = 4, handle_r = 6,
            step = 60, auto_hide = false,
            color_handle = theme.accent,
            color_track  = theme.separator,
        }
        ScrollLink.link(sv, sb)

        local sv_row = Group.new {
            orientation = "horizontal", spacing = 0,
            children = {
                { widget = sv, weight = 1 },
                { widget = sb, weight = 0 },
            },
        }
        children[#children + 1] = { widget = sv_row, weight = 1 }
    else
        -- Separador fino.
        children[#children + 1] = { widget = Text.new {
            text = "", font = "DejaVu Sans 1", min_height = 6,
            r = theme.separator_rgb[1], g = theme.separator_rgb[2],
            b = theme.separator_rgb[3],
        }, weight = 0 }

        local avail = W - 28 - 14 - 20
        children[#children + 1] = {
            widget = make_body(theme, opts.body or "", avail),
            weight = 1,
        }
    end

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
            -- Hook externo para que el consumidor libere recursos
            -- (timers, sub-widgets con start/stop) al cerrar.
            if opts.on_close then
                local ok, err = pcall(opts.on_close)
                if not ok then
                    require("lib.log").warn("textpopup",
                        "on_close fallo: %s", tostring(err))
                end
            end
        end,
    })

    win:set_root(root)

    -- Enganchar el botón × a close().
    if opts._btn_x_holder and opts._btn_x_holder.btn_x then
        opts._btn_x_holder.btn_x.opts.on_click = close
    end

    -- Instalar el interceptor en TODAS las ventanas del server
    -- excepto el popup. Los clicks sobre cualquier otra ventana
    -- (la padre, otra ventana de la misma app) cierran el popup.
    -- Antes solo se instalaba en parent_win, que podia no ser la
    -- ventana correcta segun el orden de pairs().
    local intercepted_wins = {}
    for _, w in pairs(srv.windows or {}) do
        if w ~= win then
            w._click_interceptor = interceptor_ref
            intercepted_wins[#intercepted_wins + 1] = w
        end
    end

    -- Patch de close para limpiar todos los interceptores.
    local orig_close = close
    close = function()
        for _, w in ipairs(intercepted_wins) do
            if w._click_interceptor == interceptor_ref then
                w._click_interceptor = nil
            end
        end
        intercepted_wins = {}
        orig_close()
    end

    return {
        window = win,
        close  = close,
    }
end

return M
