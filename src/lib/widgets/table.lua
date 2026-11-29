-- Table: tabla con columnas, header sortable, seleccion, hover y
-- scrollbar vertical. Extraida del visor de procesos de lane-procs
-- para reuso desde cualquier app que necesite una tabla.
--
-- API:
--   local tbl = W.Table.new {
--     theme        = T,
--     cols = {
--       { key="pid",  label="PID",  width=55, align="right", sort="pid" },
--       { key="comm", label="CMD",  flex=3,   align="left",  sort="comm" },
--     },
--     row_height   = 22,
--     visible_rows = 14,
--     sortable     = true,
--     default_sort = "pid",
--     default_dir  = "asc",
--     on_select     = function(item) ... end,
--     on_right_click= function(item) ... end,
--     on_sort_change= function(key, dir) ... end,
--     compare       = function(a, b) return bool end,
--     cell_text     = function(item, key, val) return string end,
--     cell_color    = function(item, key, val) return "#hex" end,
--     row_id        = function(item) return unique end,
--   }
--   tbl:set_items(items)
--   tbl:get_sort()       -- key, dir
--   tbl:set_sort(key, dir)
--
-- `sort` en cada col es el nombre del campo que la columna representa
-- para el consumidor (que hace el ordenamiento real). Table solo
-- trackea cual columna esta activa y su direccion; on_sort_change
-- avisa para que el consumidor regenere la lista ordenada.
--
-- `row_id` es opcional. Si esta, la seleccion se mantiene por id
-- (mas robusto si la lista se reordena). Si no, se usa igualdad de
-- referencia del item.

local Area  = require("lib.area")
local cairo = require("lib.cairo")
local pango = require("lib.pango")
local G     = require("lib.helpers.graphics")

local ScrollView = require("lib.widgets.scrollview")
local ScrollBar  = require("lib.widgets.scrollbar")
local ScrollLink = require("lib.widgets.scrolllink")

local M = {}

local COL_GAP  = 6
local COL_PAD  = 8
local MIN_FLEX = 60

local function draw_aligned(cr, text, font, color, x, y, w, h, align)
    if not text or text == "" then return end
    local tw = pango.measure(text, font)
    local tx = x
    if align == "right"  then tx = x + w - tw end
    if align == "center" then tx = x + (w - tw) / 2 end
    local _, th = pango.measure(text, font)
    local ty = y + (h - th) / 2
    pango.draw_text(cr, tx, ty, text, font, color)
end

local function compute_cols(cols, avail)
    local fixed_sum, flex_total = 0, 0
    for _, c in ipairs(cols) do
        if c.flex then flex_total = flex_total + c.flex
        else            fixed_sum  = fixed_sum  + (c.width or 0) end
    end
    local gaps = COL_GAP * (#cols - 1)
    local used = fixed_sum + gaps + COL_PAD * 2
    local free = avail - used

    local out = {}
    if free < MIN_FLEX then
        for _, c in ipairs(cols) do
            out[#out + 1] = c.flex and MIN_FLEX or (c.width or MIN_FLEX)
        end
    else
        for _, c in ipairs(cols) do
            if c.flex then
                out[#out + 1] = math.floor(free * c.flex / flex_total)
            else
                out[#out + 1] = c.width or MIN_FLEX
            end
        end
    end
    return out
end

-- ── Header interno ──────────────────────────────────────────
local Header = setmetatable({}, { __index = Area })
Header.__index = Header

function Header.new(table)
    local self = setmetatable(Area.new({}), Header)
    self.table   = table
    self.min_h   = table.row_height
    self.max_h   = table.row_height
    self.min_w   = 100
    self.max_w   = 10000
    return self
end

function Header:draw(cr)
    local T    = self.table.theme
    local cols = self.table.cols
    local avail = self:getWidth()
    if avail < 50 then return end
    local widths = compute_cols(cols, avail)
    local font = self.table.opts.header_font or "DejaVu Sans Bold 10"

    -- Fondo tenue del header (distinto de las filas) + borde
    -- inferior 1px que separa del listado.
    if T and T.bg_focus then
        local r, g, b = G.hex_to_rgba(T.bg_focus)
        cairo.set_rgba(cr, r, g, b, 0.40)
        cairo.rectangle(cr, self.x0, self.y0, avail, self:getHeight())
        cairo.fill(cr)
    end
    if T and T.separator then
        local r, g, b = G.hex_to_rgba(T.separator)
        cairo.set_rgba(cr, r, g, b, 0.6)
        cairo.set_line_width(cr, 1)
        cairo.move_to(cr, self.x0, self.y0 + self:getHeight() - 0.5)
        cairo.line_to(cr, self.x0 + avail,
                      self.y0 + self:getHeight() - 0.5)
        cairo.stroke(cr)
    end

    local x = self.x0 + COL_PAD
    for i, c in ipairs(cols) do
        local active = (c.key == self.table._sort_key)
        local color = active
            and (T and T.accent or "#8ec07c")
            or  (T and T.muted  or "#928374")
        local mark = ""
        if active and self.table.sortable then
            mark = (self.table._sort_dir == "desc") and "  v" or "  ^"
        end
        local text = (c.label or "") .. mark
        local r, g, b = G.hex_to_rgba(color)
        local tw = pango.measure(text, font)
        local tx = x
        if c.align == "right"  then tx = x + widths[i] - tw end
        if c.align == "center" then tx = x + (widths[i] - tw) / 2 end
        local _, th = pango.measure(text, font)
        local ty = self.y0 + (self:getHeight() - th) / 2
        pango.draw_text(cr, tx, ty, text, font, { r = r, g = g, b = b })
        x = x + widths[i] + COL_GAP
    end
end

function Header:on_mouse_press(mx, my, button)
    if button ~= 1 then return end
    if not self.table.sortable then return end
    local cols  = self.table.cols
    local avail = self:getWidth()
    if avail < 50 then return end
    local widths = compute_cols(cols, avail)
    local x = COL_PAD
    for i, c in ipairs(cols) do
        if mx >= x and mx < x + widths[i] then
            local t = self.table
            if t._sort_key == c.key then
                t._sort_dir = (t._sort_dir == "desc") and "asc" or "desc"
            else
                t._sort_key = c.key
                t._sort_dir = "desc"
            end
            if t.opts.on_sort_change then
                t.opts.on_sort_change(t._sort_key, t._sort_dir)
            end
            t:damage()
            return
        end
        x = x + widths[i] + COL_GAP
    end
end

-- ── Table ───────────────────────────────────────────────────
local Table = setmetatable({}, { __index = Area })
Table.__index = Table

function Table.new(opts)
    opts = opts or {}
    local self = setmetatable(Area.new(opts), Table)
    self.opts       = opts
    self.theme      = opts.theme
    self.cols       = opts.cols or {}
    self.row_height = opts.row_height or 22
    self.sortable   = opts.sortable ~= false
    self._sort_key  = opts.default_sort or (self.cols[1] and self.cols[1].key)
    self._sort_dir  = opts.default_dir or "asc"
    self._selected  = nil

    self.header = Header.new(self)

    self.list = ScrollView.new {
        row_height = self.row_height,
        bg_color   = opts.bg_color
                     or (self.theme and self.theme.bg_card),
        min_width  = opts.min_width or 300,
        min_height = self.row_height * (opts.visible_rows or 14),
        compare    = opts.compare,
        on_click   = function(item)
            -- Detección de doble click (mismo patrón que breadcrumb).
            local now = require("lib.timer").now_ms()
            local id  = opts.row_id and opts.row_id(item)
                        or (item and item.pkg)
                        or tostring(item)
            local is_double = (self._last_click_id == id)
                and (now - self._last_click_t) < 400
            if is_double then
                self._last_click_t  = 0
                self._last_click_id = nil
                if opts.on_double then opts.on_double(item) end
                -- En doble click, no disparar on_select.
                self:damage()
                return
            end
            self._last_click_t  = now
            self._last_click_id = id
            self._selected = item
            self:damage()
            if opts.on_select then opts.on_select(item) end
        end,
        on_right_click = function(item)
            self._selected = item
            -- Sin damage acá, el resaltado de "seleccionado" no
            -- aparecía hasta el próximo refresh del consumidor
            -- (2s en lane-procs). El on_select sí daña; esto
            -- iguala el comportamiento visual.
            self:damage()
            if opts.on_right_click then opts.on_right_click(item) end
        end,
    }
    self.list.draw_row = function(cr, item, idx, y, rh, width, hover)
        self:_draw_row(cr, item, idx, y, rh, width, hover)
    end
    -- Bug #2 del toolkit: el Window dispara active.opts.on_click en
    -- ButtonRelease (con args erroneos). Con el callback todavia en
    -- opts, el ScrollView lo recibe DOS veces: una en
    -- on_mouse_press (item, idx) y otra en el release (list, button).
    -- La segunda pisaba la seleccion con el widget en vez del item.
    -- Neutralizamos la copia en opts; el callback real vive en
    -- self.list.on_click y se dispara solo una vez.
    self.list.opts.on_click = nil

    self.slider = ScrollBar.new {
        orientation  = "vertical",
        width = 16, thickness = 5, handle_r = 6,
        step = self.row_height * 3,
        color_handle = self.theme and self.theme.accent,
        color_track  = self.theme and self.theme.separator,
        auto_hide = false,
    }
    ScrollLink.link(self.list, self.slider)

    return self
end

function Table:_same(a, b)
    if not a or not b then return a == b end
    if self.opts.row_id then
        return self.opts.row_id(a) == self.opts.row_id(b)
    end
    return a == b
end

function Table:_draw_row(cr, item, idx, y, rh, width, hover)
    if not item then return end
    local T = self.theme

    if self._selected and self:_same(self._selected, item) then
        local r, g, b = G.hex_to_rgba(T and T.accent or "#8ec07c")
        cairo.set_rgba(cr, r, g, b, 0.20)
        cairo.rectangle(cr, 0, y, width, rh); cairo.fill(cr)
        cairo.set_rgb(cr, r, g, b)
        cairo.rectangle(cr, 2, y + 5, 3, rh - 10)
        cairo.fill(cr)
    elseif hover then
        local r, g, b = G.hex_to_rgba(T and T.separator or "#504945")
        cairo.set_rgba(cr, r, g, b, 0.35)
        cairo.rectangle(cr, 0, y, width, rh); cairo.fill(cr)
    elseif idx % 2 == 0 then
        local r, g, b = G.hex_to_rgba(T and T.separator or "#504945")
        cairo.set_rgba(cr, r, g, b, 0.20)
        cairo.rectangle(cr, 0, y, width, rh); cairo.fill(cr)
    end

    local widths = compute_cols(self.cols, width)
    local x = COL_PAD
    local font = self.opts.cell_font or "DejaVu Sans 10"
    local default_fg = (T and (T.fg_normal or T.fg)) or "#ebdbb2"

    for i, col in ipairs(self.cols) do
        local val = item[col.key]
        local text, color
        if self.opts.cell_text then
            text = self.opts.cell_text(item, col.key, val)
        else
            text = tostring(val or "")
        end
        if self.opts.cell_color then
            color = self.opts.cell_color(item, col.key, val)
        end
        color = color or default_fg

        local r, g, b = G.hex_to_rgba(color)
        cairo.save(cr)
        cairo.rectangle(cr, x, y, widths[i], rh); cairo.clip(cr)

        -- Icono opcional. col.reserve_icon (px) reserva espacio
        -- siempre, aunque el icono no este cargado todavia.
        local icon_w = 0
        if col.reserve_icon and col.reserve_icon > 0 then
            icon_w = col.reserve_icon
        end
        if self.opts.cell_icon then
            local surface = self.opts.cell_icon(item, col.key)
            if surface then
                local sw = cairo.surface_width(surface)
                local sh = cairo.surface_height(surface)
                if sw and sw > 0 and sh and sh > 0 then
                    -- Tamano: el que pida la columna o el maximo
                    -- que quepa en la fila.
                    local max_sz = col.icon_size or (rh - 6)
                    local avail_w = (col.reserve_icon or (rh - 6))
                    local icon_sz = math.min(max_sz, avail_w)
                    local scale = math.min(icon_sz / sw, icon_sz / sh)
                    local dw, dh = sw * scale, sh * scale
                    local ix = x + 4
                    local iy = y + (rh - dh) / 2
                    cairo.draw_surface(cr, surface, ix, iy, dw, dh)
                    if not col.reserve_icon then
                        icon_w = dw + 8
                    end
                end
            end
        end

        if icon_w > 0 then
            local tw = require("lib.pango").measure(text, font)
            local tx = x + icon_w
            if col.align == "right" then
                tx = x + widths[i] - tw
            elseif col.align == "center" then
                tx = x + icon_w + (widths[i] - icon_w - tw) / 2
            end
            local _, th = require("lib.pango").measure(text, font)
            local ty = y + (rh - th) / 2
            require("lib.pango").draw_text(cr, tx, ty, text, font,
                { r = r, g = g, b = b })
        else
            draw_aligned(cr, text, font,
                { r = r, g = g, b = b },
                x, y, widths[i], rh, col.align or "left")
        end
        cairo.restore(cr)
        x = x + widths[i] + COL_GAP
    end
end

-- item_at(gx, gy): devuelve el item de la fila cuyo rect contiene
-- las coordenadas globales (gx, gy), o nil. Lo usan consumidores
-- para hit-testear sin reimplementar la aritmética de filas (offset,
-- row_height, header) cuando reciben clicks capturados por otro
-- widget (ej. context menu con grab_pointer).
function Table:item_at(gx, gy)
    local list = self.list
    if not list then return nil end
    if gx < list.x0 or gx >= list.x1 or gy < list.y0 or gy >= list.y1 then
        return nil
    end
    local local_x = gx - list.x0
    local local_y = gy - list.y0
    local idx = math.floor((local_y + list.offset) / list.row_height) + 1
    if idx < 1 or idx > #list.items then return nil end
    return list.items[idx], idx
end

function Table:set_items(items)
    self.list:set_items(items)
    -- Forzar damage explicito. El ScrollView con comparador decide
    -- no dañar si los items en cada indice son "iguales" segun el
    -- compare. Cuando el consumidor solo cambia el ORDEN de la
    -- lista, los items siguen siendo los mismos y el diffing cree
    -- que no hay nada que repintar. Reordenar es una operacion
    -- explicita: el widget tiene que repintarse si o si.
    self.list:damage()
    self:damage()
end

function Table:get_items()
    return self.list.items
end

function Table:get_selected()
    return self._selected
end

function Table:get_sort()
    return self._sort_key, self._sort_dir
end

function Table:set_sort(key, dir)
    self._sort_key = key
    self._sort_dir = dir or self._sort_dir
    self:damage()
end

function Table:askMinMax(minw, minh, maxw, maxh)
    local hmin = self.row_height
    local lmin_w, lmin_h = self.list:askMinMax(0, 0, 0, 0)
    return minw + (lmin_w or 200), minh + hmin + (lmin_h or 100),
           maxw + 10000, maxh + 10000
end

function Table:layout(x0, y0, x1, y1)
    Area.layout(self, x0, y0, x1, y1)
    local hh = self.row_height
    local sw = 14

    self.header:layout(x0, y0, x1 - sw, y0 + hh)
    self.list:layout(x0, y0 + hh, x1 - sw, y1)
    self.slider:layout(x1 - sw, y0 + hh, x1, y1)
end

function Table:set_window(win)
    self.window = win
    self.header.window = win
    self.list.window = win
    if self.list.set_window then self.list:set_window(win) end
    self.slider.window = win
    if self.slider.set_window then self.slider:set_window(win) end
end

function Table:getByXY(x, y)
    if x < self.x0 or x >= self.x1 or y < self.y0 or y >= self.y1 then
        return nil
    end
    local h = self.header:getByXY(x, y)
    if h then return h end
    local l = self.list:getByXY(x, y)
    if l then return l end
    local s = self.slider:getByXY(x, y)
    if s then return s end
    return self
end

function Table:draw(cr)
    self.header:draw(cr)
    self.list:draw(cr)
    self.slider:draw(cr)

    -- Empty state: si el consumidor pasó opts.empty_text y no
    -- hay items, dibujar el mensaje centrado en el área del
    -- listado.
    local et = self.opts.empty_text
    if et and et ~= "" and #self.list.items == 0 then
        local T = self.theme
        local m = (T and T.muted) or "#928374"
        local r, g, b = G.hex_to_rgba(m)
        local font = "DejaVu Sans 11"
        local tw = pango.measure(et, font)
        local _, th = pango.measure(et, font)
        local lx0 = self.list.x0
        local ly0 = self.list.y0
        local lw  = self.list:getWidth()
        local lh  = self.list:getHeight()
        pango.draw_text(cr, lx0 + (lw - tw) / 2,
            ly0 + (lh - th) / 2, et, font,
            { r = r, g = g, b = b })
    end
end

M.new = function(opts) return Table.new(opts) end

return M
