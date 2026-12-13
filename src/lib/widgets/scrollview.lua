-- ScrollView: lista con scroll pixel-perfect.
-- El contenido se dibuja via un callback draw_row(cr, item, idx,
-- y, row_h, width, hover, view). El ScrollView se encarga del
-- clip, el translate por el offset y el filtro de filas visibles.
--
-- Portado de widgets/cairo/scrollview.lua (Awesome). Cambios
-- respecto al original:
--   * Subclase de Area en vez de wibox.widget.
--   * on_mouse_move / on_wheel / on_mouse_press para hover y clicks.
--   * Sin cache de Pango layouts. Cada fila usa pango.draw_text
--     que crea su layout desde cero. Es mas lento pero elimina el
--     bug original de "solo dibuja la primera fila".
--   * Sin escritura a /tmp/sv-loop.log.

local Area  = require("lib.area")
local cairo = require("lib.cairo")
local G     = require("lib.helpers.graphics")

local ScrollView = setmetatable({}, { __index = Area })
ScrollView.__index = ScrollView

-- opts:
--   row_height      : alto de cada fila (default 18)
--   draw_row        : function(cr, item, idx, y, row_h, width, hover, self, scroll_x)
--                     Obligatorio. Debe dibujar el item en (0, y) y
--                     hasta (width, y + row_h).
--   on_click        : function(item, idx)
--   on_right_click  : function(item, idx)
--   on_blank_click  : function() — click izquierdo en zona vacia
--                     (debajo del ultimo item). Opcional.
--   bg_color        : "#hex" fondo (default transparente)
--   items           : lista inicial (opcional)
function ScrollView.new(opts)
    opts = opts or {}
    local self = setmetatable(Area.new(opts), ScrollView)

    self.row_height     = opts.row_height or 18
    self.draw_row       = opts.draw_row
    self.on_click       = opts.on_click
    self.on_right_click = opts.on_right_click
    self.on_blank_click = opts.on_blank_click
    self.bg_color       = opts.bg_color
    -- Modo widget: en vez de items+draw_row, se le pasa un widget
    -- (Group) que se desplaza como un bloque. content_h declara su
    -- alto virtual; si es mayor que la altura visible, scrollea.
    -- Mutuamente exclusivo con items+draw_row.
    self.content        = opts.content
    self.content_h      = opts.content_h or 0

    self.items      = {}
    self.offset     = 0
    self.offset_max = 0
    -- Scroll horizontal. offset_x se pasa a draw_row como 8vo
    -- argumento para que el consumidor decida como aplicarlo (por
    -- ejemplo, dibujar columnas fijas o texto largo). content_w
    -- lo setea el consumidor via set_content_width; offset_x_max
    -- se recalcula en _recalc_max.
    self.offset_x     = 0
    self.offset_x_max = 0
    self.content_w    = 0
    self.hover_idx  = -1
    self.change_cbs = {}

    if opts.items then self:set_items(opts.items) end

    self.min_w = opts.min_width  or 100
    self.min_h = opts.min_height or 100
    self.max_w = 10000
    self.max_h = 10000

    return self
end

function ScrollView:on_change(fn)
    self.change_cbs[#self.change_cbs + 1] = fn
end

function ScrollView:_notify(silent)
    if silent then return end
    for _, fn in ipairs(self.change_cbs) do
        fn(self.offset, self.offset_max,
           self.offset_x, self.offset_x_max)
    end
end

function ScrollView:set_content_height(h)
    h = h or 0
    if h == self.content_h then return end
    self.content_h = h
    self:_recalc_max()
    self:set_offset(self.offset)
    self:damage()
end

function ScrollView:_recalc_max()
    local view_h = self:getHeight()
    if self.content then
        self.offset_max = math.max(0, self.content_h - view_h)
    else
        self.offset_max = math.max(0, #self.items * self.row_height - view_h)
    end

    if self.offset > self.offset_max then self.offset = self.offset_max end
    self:_recalc_offset_x_max()
end

-- Compara dos items para decidir si una fila necesita repintado.
-- Sin opts.compare, cualquier cambio en la lista fuerza redraw
-- completo del scrollview.
function ScrollView:_items_equal(a, b)
    if a == b then return true end
    if not a or not b then return false end
    if not self.opts.compare then return false end
    return self.opts.compare(a, b)
end

function ScrollView:set_items(items)
    items = items or {}
    local old = self.items
    self.items = items
    self:_recalc_max()

    -- Sin comparador: redraw completo (comportamiento previo).
    if not self.opts.compare then
        self.hover_idx = -1
        self:damage()
        self:_notify(false)
        return
    end

    -- Sin rect valido (widget aun no layouted) o lista cambio de
    -- tamaño: dañar todo. El diff granular solo tiene sentido
    -- cuando el widget ya tiene posicion en pantalla.
    if self.x1 <= self.x0 or self.y1 <= self.y0 or #items ~= #old then
        self.hover_idx = -1
        self:damage()
        self:_notify(false)
        return
    end

    local row_h = self.row_height
    local view_h = self:getHeight()
    local first = math.floor(self.offset / row_h)
    local last_visible = first + math.ceil(view_h / row_h)

    local any = false
    for i = 1, #items do
        if not self:_items_equal(old[i], items[i]) then
            -- Solo dañar si la fila esta visible.
            if i - 1 >= first and i - 1 <= last_visible then
                local rel = (i - 1) - first
                local y0 = self.y0 + rel * row_h
                local y1 = y0 + row_h
                if y1 > self.y1 then y1 = self.y1 end
                if y0 < self.y1 and self.window then
                    self.window:add_damage(self.x0, y0, self.x1, y1)
                    any = true
                end
            end
        end
    end

    if any then
        -- Nada mas: el damage_list ya tiene los rects
    else
        -- No hay filas distintas: no hay que repintar.
    end
    -- No notificar cambio de offset (no cambió).
end

function ScrollView:set_offset(px, silent)
    if px < 0 then px = 0 end
    if px > self.offset_max then px = self.offset_max end
    if math.abs(px - self.offset) < 0.01 then return end
    self.offset = px
    self:damage()
    self:_notify(silent)
end

function ScrollView:get_offset()     return self.offset end
function ScrollView:get_offset_max() return self.offset_max end

-- Scroll horizontal. El consumidor decide content_w (ancho total
-- del contenido virtual). offset_x se pasa a draw_row.
function ScrollView:set_offset_x(px, silent)
    px = px or 0
    if px < 0 then px = 0 end
    if px > self.offset_x_max then px = self.offset_x_max end
    if px == self.offset_x then return end
    self.offset_x = px
    if not silent then
        self:damage()
        self:_notify(false)
    end
end

function ScrollView:get_offset_x()     return self.offset_x end
function ScrollView:get_offset_x_max() return self.offset_x_max end

function ScrollView:set_content_width(w)
    w = w or 0
    if w == self.content_w then return end
    self.content_w = w
    self:_recalc_offset_x_max()
    self:set_offset_x(self.offset_x)  -- re-clamp
end

function ScrollView:get_content_width() return self.content_w end

function ScrollView:_recalc_offset_x_max()
    local visible = self:getWidth()
    local m = self.content_w - visible
    if m < 0 then m = 0 end
    self.offset_x_max = m
    if self.offset_x > m then self.offset_x = m end
    if self.offset_x < 0 then self.offset_x = 0 end
end
function ScrollView:get_row_height() return self.row_height end
function ScrollView:get_count()      return #self.items end

function ScrollView:layout(x0, y0, x1, y1)
    Area.layout(self, x0, y0, x1, y1)
    self:_recalc_offset_x_max()
    self:_recalc_max()
    if self.content then
        -- El contenido se posiciona a y0 y se traslada en draw.
        -- No aplicamos offset acá: eso lo hace draw con translate.
        self.content:layout(x0, y0, x1, y0 + self.content_h)
        -- Reinstalar forwarders: los hijos agregados desde el
        -- ultimo layout (por ejemplo lineas de permisos agregadas
        -- en refresh) no los tenian y la rueda se perdia.
        self:_install_wheel_forwarders()
    end

end

-- Instala un forwarder de on_wheel en todo el arbol de content.
-- Area.on_wheel es no-op; sin forwarder, la rueda se pierde en el
-- hijo mas profundo y nunca llega al ScrollView. Idempotente: solo
-- asigna si el hijo tiene el default.
function ScrollView:_install_wheel_forwarders()
    if not self.content then return end
    local Area_ref = require("lib.area")
    local scroll = self
    local function walk(w)
        if not w then return end
        -- Referencia al ScrollView padre. Area:should_draw() y
        -- Area:damage() la usan para traducir sus coords
        -- virtuales (antes del translate(-offset) en draw) a
        -- coords reales del viewport antes de comparar con
        -- damage_list. Sin esto: o no hay culling (hover anim se
        -- satura y se ve cortada) o hay ghosting.
        w._scroll_parent = scroll
        if not w.window and scroll.window then
            w.window = scroll.window
        end
        if w.on_wheel == Area_ref.on_wheel then
            w.on_wheel = function(_, dir) scroll:on_wheel(dir) end
        end
        for _, c in ipairs(w.children or {}) do
            walk(c)
        end
        if w.content and w.content ~= w then
            walk(w.content)
        end
    end
    walk(self.content)
end

function ScrollView:set_window(win)
    self.window = win
    -- Propagar window al content. Sin esto, los Text/Group/Card
    -- internos quedan con window=nil y damage() es no-op: los
    -- updates dinámicos (set_text en un timer) nunca redibujan.
    -- Bug visible en lane-procs/proc_detail: los valores de CPU,
    -- I/O y memoria se quedaban congelados.
    if self.content then
        if self.content.set_window then
            self.content:set_window(win)
        else
            self.content.window = win
        end
    end
    self:_install_wheel_forwarders()
end

function ScrollView:draw(cr)
    local x, y = self.x0, self.y0
    local w, h = self:getWidth(), self:getHeight()

    cairo.save(cr)
    cairo.rectangle(cr, x, y, w, h)
    cairo.clip(cr)
    cairo.new_path(cr)

    if self.content then
        -- Modo widget: trasladar y dibujar. El fondo (si bg_color)
        -- ya se pintó abajo.
        if self.bg_color then
            G.set_color(cr, self.bg_color)
            cairo.rectangle(cr, x, y, w, h)
            cairo.fill(cr)
            cairo.new_path(cr)
        end
        cairo.save(cr)
        cairo.translate(cr, 0, -self.offset)
        self.content:draw(cr)
        cairo.restore(cr)
        cairo.restore(cr)
        cairo.new_path(cr)
        return
    end

    if self.bg_color then
        G.set_color(cr, self.bg_color)
        cairo.rectangle(cr, x, y, w, h)
        cairo.fill(cr)
        cairo.new_path(cr)
    end

    local row_h = self.row_height
    if #self.items > 0 and self.draw_row then
        local first = math.floor(self.offset / row_h)
        local last  = math.min(first + math.ceil(h / row_h),
                               #self.items - 1)
        local y0 = y - (self.offset - first * row_h)

        for i = first, last do
            local idx = i + 1
            local ry = y0 + (i - first) * row_h

            cairo.save(cr)
            cairo.new_path(cr)
            cairo.translate(cr, x, 0)
            self.draw_row(cr, self.items[idx], idx, ry, row_h, w,
                          self.hover_idx == idx, self, self.offset_x)
            cairo.new_path(cr)
            cairo.restore(cr)
        end
    end

    cairo.restore(cr)
    cairo.new_path(cr)
end

-- Hover de fila segun la posicion local del cursor.
-- Daña solo la fila indicada (o nada si no esta visible).
function ScrollView:_damage_row(idx)
    if idx < 1 or not self.window then return end
    local row_h = self.row_height
    local view_h = self:getHeight()
    local first = math.floor(self.offset / row_h)
    local rel = idx - first - 1
    if rel < 0 then return end
    -- Restar la fraccion del offset para alinear el damage con la
    -- posicion real de la fila. Sin esto, con offsets que no son
    -- multiplos exactos de row_height (por ejemplo el tick de la
    -- rueda cuando vale media fila), el rectangulo queda desplazado
    -- por esa fraccion y el hover deja una banda sin repintar.
    local frac = self.offset - first * row_h
    local y0 = self.y0 + rel * row_h - frac
    local y1 = y0 + row_h
    if y0 >= self.y1 then return end
    if y1 > self.y1 then y1 = self.y1 end
    if y0 < self.y0 then y0 = self.y0 end
    self.window:add_damage(self.x0, y0, self.x1, y1)
end

function ScrollView:on_mouse_move(mx, my)
    if self.content then
        -- Coordenadas locales al content.
        local cy = my + self.offset
        local hit = self.content:getByXY(self.x0 + mx, self.y0 + cy)
        if hit and hit.on_mouse_move then
            hit:on_mouse_move(self.x0 + mx - hit.x0, self.y0 + cy - hit.y0)
        end
        -- Redibujar todo el rect: el contenido puede haber cambiado
        -- el hover de un boton y no podemos dañar solo esa celda sin
        -- conocer las coords globales reales.
        self:damage()
        return
    end
    -- ... resto (items+draw_row) sigue igual
end

-- Mouse fuera del scrollview
function ScrollView:set_hover(v)
    Area.set_hover(self, v)
    if not v and self.hover_idx ~= -1 then
        self.hover_idx = -1
        self:damage()
    end
end

function ScrollView:on_wheel(direction)
    if direction == 4 then
        self:set_offset(self.offset - self.row_height * 3)
    elseif direction == 5 then
        self:set_offset(self.offset + self.row_height * 3)
    end
end

-- En modo content, el hit test traduce al coords internas del
-- content (my + offset) y devuelve el hijo mas profundo. Sin esto,
-- el Window siempre recibe el ScrollView y los botones hijos nunca
-- reciben clicks.
function ScrollView:askMinMax(minw, minh, maxw, maxh)
    -- min_w bajo: el ScrollView se estira con su weight, pero puede
    -- achicarse hasta 80px sin forzar al padre a crecer. max_w alto
    -- pero no infinito (10000 era demasiado y permitia overflow).
    local cmin_w, cmin_h = 80, 60
    if self.content then
        local _, ch = self.content:askMinMax(0, 0, 0, 0)
        cmin_h = ch or cmin_h
    end
    return minw + cmin_w, minh + cmin_h,
           maxw + 5000, maxh + 5000
end

function ScrollView:getByXY(x, y)
    if x < self.x0 or x >= self.x1 or y < self.y0 or y >= self.y1 then
        return nil
    end
    if self.content then
        local cy = y + self.offset
        local child = self.content:getByXY(x, cy)
        if child then return child end
        return self
    end
    return self
end

function ScrollView:on_mouse_press(mx, my, button)
    if self.window and self.window.server
       and self.window.server.is_input_blocked
       and self.window.server:is_input_blocked() then
        return
    end

    if self.content then
        -- El Window ya enruta al hijo correcto vía getByXY. Si el
        -- hit fue un hijo, esta función no se llama. Llegar acá
        -- significa que el click cayó en el propio ScrollView (zona
        -- vacía): no hacer nada.
        return
    end

    local idx = math.floor((my + self.offset) / self.row_height) + 1
    local item = self.items[idx]
    if not item then
        -- Zona vacia del listado: el click izquierdo puede
        -- deseleccionar (el consumidor decide via on_blank_click).
        if button == 1 and self.on_blank_click then
            self.on_blank_click()
        end
        return
    end
    if button == 1 and self.on_click then
        self.on_click(item, idx)
    elseif button == 3 and self.on_right_click then
        self.on_right_click(item, idx, mx, my)
    end
end

return ScrollView
