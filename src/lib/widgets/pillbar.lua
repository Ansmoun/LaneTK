-- PillBar: fila horizontal de pills con animación de expansión.
--
-- Comportamiento:
--   - Cada pill tiene un estado "colapsado" (solo icono) y
--     "expandido" (icono + label).
--   - Una pill se expande al hover. La pill activa también está
--     expandida por defecto.
--   - Si hay hover sobre una pill distinta a la activa, la activa
--     se colapsa y solo la del hover queda expandida. Esto evita
--     que dos pills compitan por atención y mantiene el ancho
--     acotado.
--
-- Layout:
--   - askMinMax reserva el ancho de TODAS las pills colapsadas más
--     el delta de una sola expansión. El contenedor no cambia de
--     tamaño durante la animación (no reflow).
--   - _position recalcula x0/x1 de cada pill en cada frame según su
--     hover_t actual.
--
-- Uso típico:
--   local bar = W.PillBar.new {
--       theme = T,
--       items = {
--           { id="home",  label="Recientes", icon="tab-home" },
--           { id="games", label="Juegos",    icon="tab-chip" },
--       },
--       active_id = "home",
--       on_click  = function(id) ... end,
--   }

local Area  = require("lib.area")
local cairo = require("lib.cairo")
local pango = require("lib.pango")
local G     = require("lib.helpers.graphics")
local Icons = require("lib.icons")
local anim  = require("lib.anim")

local PillBar = setmetatable({}, { __index = Area })
PillBar.__index = PillBar

-- opts:
--   theme       : paleta (usada para accent, fg, separator, bg_focus)
--   items       : array de { id, label, icon, color? }
--   active_id   : id de la pill inicialmente activa
--   on_click    : function(id)
--   align       : "left" | "center" | "right" (default "left")
--   spacing     : espacio entre pills (default 4)
--   pad_x       : padding horizontal interno (default 10)
--   gap_icon    : separación icono-texto (default 8)
--   icon_size   : tamaño del icono en px (default 16)
--   row_h       : alto de las pills (default 28)
--   font        : fuente del label (default "DejaVu Sans 10")
--   expand_ms   : duración de la animación (default 180)
--   expand_mode : "hover" (default) | "active" | "always"
function PillBar.new(opts)
    opts = opts or {}
    local self = setmetatable(Area.new(opts), PillBar)
    self.theme       = opts.theme or {}
    self.on_click    = opts.on_click
    -- El Window llama opts.on_click(active, detail) en ButtonRelease.
    -- Si dejamos el callback ahí, se dispara con el widget como
    -- primer argumento (en vez del id), rompiendo el contrato del
    -- usuario. Lo limpiamos para que solo on_mouse_press lo invoque.
    if self.opts then self.opts.on_click = nil end
    self.align       = opts.align or "left"
    self.spacing     = opts.spacing or 4
    self.pad_x       = opts.pad_x or 10
    self.gap_icon    = opts.gap_icon or 8
    self.icon_size   = opts.icon_size or 16
    self.row_h       = opts.row_h or 28
    self.font        = opts.font or "DejaVu Sans 10"
    self.expand_ms   = opts.expand_ms or 180
    self.expand_mode = opts.expand_mode or "hover"

    self.items       = {}
    self.active_id   = opts.active_id
    self.hover_id    = nil
    self._anim_handles = {}

    self.min_h, self.max_h = self.row_h, self.row_h
    self.min_w = 0
    self.max_w = 10000

    for _, it in ipairs(opts.items or {}) do
        self:add(it)
    end
    return self
end

function PillBar:add(it)
    local label = it.label or ""
    local tw = pango.measure(label, self.font)
    local icon_only_w = self.pad_x * 2 + self.icon_size
    local expanded_w  = self.pad_x * 2 + self.icon_size
                        + (label ~= "" and (self.gap_icon + tw) or 0)
    local pill = {
        id = it.id, label = label, icon = it.icon,
        color = it.color,
        icon_only_w = icon_only_w,
        expanded_w  = expanded_w,
        hover_t     = 0,
        x0 = 0, x1 = 0,
    }
    -- Si el id coincide con active_id, arranca expandida.
    if pill.id == self.active_id then
        pill.hover_t = 1
    end
    self.items[#self.items + 1] = pill
    self:damage()
    return pill
end

function PillBar:set_items(list)
    self.items = {}
    for _, it in ipairs(list or {}) do
        self:add(it)
    end
    self:damage()
end

function PillBar:set_active(id)
    if self.active_id == id then return end
    self.active_id = id
    -- Animación: la nueva activa expande, el resto colapsa.
    -- El hover solo cambia el tinte, no el ancho.
    for _, p in ipairs(self.items) do
        self:_animate_pill(p, p.id == id and 1 or 0)
    end
end

-- Hover: solo cambia el tinte de fondo. NO expande ni anima el
-- ancho — la expansión se reserva al click (set_active).
function PillBar:set_hover(id)
    if self.hover_id == id then return end
    self.hover_id = id
    self:damage()
end

-- Ancho actual de un pill (interpolado).
local function pill_current_w(p)
    return p.icon_only_w + (p.expanded_w - p.icon_only_w) * p.hover_t
end

-- Anima hover_t hacia target. Usa anim.tween_custom si está ready,
-- sino salta directo.
function PillBar:_animate_pill(p, target)
    if self._anim_handles[p] then
        self._anim_handles[p]:cancel()
        self._anim_handles[p] = nil
    end
    local from = p.hover_t
    if math.abs(target - from) < 0.001 then
        p.hover_t = target
        self:_tick()
        return
    end
    if anim.is_ready() then
        local dur = math.max(20, self.expand_ms * math.abs(target - from))
        self._anim_handles[p] = anim.tween_custom(self,
            function(eased)
                p.hover_t = from + (target - from) * eased
                self:_tick()
            end,
            dur, anim.EASE.out_cubic,
            function()
                p.hover_t = target
                self._anim_handles[p] = nil
                self:_tick()
            end)
    else
        p.hover_t = target
        self:_tick()
    end
end

-- Fuerza reposición + damage del rect del widget.
function PillBar:_tick()
    self:_position()
    if self.window then
        self.window:add_damage(self.x0, self.y0, self.x1, self.y1)
    end
end

-- Calcula x0/x1 de cada pill según hover_t actual. Se llama en
-- cada tick de animación y en layout().
function PillBar:_position()
    if self.x1 <= self.x0 then return end
    local total = 0
    for i, p in ipairs(self.items) do
        if i > 1 then total = total + self.spacing end
        total = total + pill_current_w(p)
    end
    local cx
    if self.align == "left" then
        cx = self.x0
    elseif self.align == "right" then
        cx = self.x1 - total
    else
        cx = self.x0 + (self:getWidth() - total) / 2
    end
    local y = self.y0
    local h = self:getHeight()
    for i, p in ipairs(self.items) do
        local w = pill_current_w(p)
        p.x0 = cx
        p.x1 = cx + w
        p.y0 = y
        p.y1 = y + h
        cx = cx + w + self.spacing
    end
end

function PillBar:layout(x0, y0, x1, y1)
    Area.layout(self, x0, y0, x1, y1)
    self:_position()
end

function PillBar:askMinMax(minw, minh, maxw, maxh)
    -- Reserva: todas las pills en su ancho COLAPSADO + el delta de
    -- una sola expansión (porque solo una puede estar expandida a
    -- la vez). Así el layout no cambia de tamaño durante la
    -- animación.
    local total = 0
    local max_expand_delta = 0
    for i, p in ipairs(self.items) do
        if i > 1 then total = total + self.spacing end
        total = total + p.icon_only_w
        local delta = p.expanded_w - p.icon_only_w
        if delta > max_expand_delta then max_expand_delta = delta end
    end
    total = total + max_expand_delta
    return minw + total, minh + self.min_h,
           maxw + total, maxh + self.max_h
end

function PillBar:draw(cr)
    local T = self.theme
    local accent = T.accent_rgb or { 0.9, 0.7, 0.4 }
    local fg     = T.fg_rgb     or { 0.9, 0.9, 0.9 }
    local sep    = T.separator_rgb or { 0.3, 0.3, 0.3 }

    for _, p in ipairs(self.items) do
        local w = p.x1 - p.x0
        local h = p.y1 - p.y0
        local is_active = (p.id == self.active_id)
        local is_hover  = (p.id == self.hover_id)

        -- Fondo
        if is_active then
            cairo.set_rgba(cr, accent[1], accent[2], accent[3], 0.15)
            cairo.rounded_rect(cr, p.x0, p.y0, w, h, h / 2)
            cairo.fill(cr)
        elseif is_hover then
            cairo.set_rgba(cr, sep[1], sep[2], sep[3], 0.35)
            cairo.rounded_rect(cr, p.x0, p.y0, w, h, h / 2)
            cairo.fill(cr)
        end

        -- Icono (siempre a la izquierda del pill)
        local surf = Icons.surface(p.icon, self.icon_size)
        local ix = p.x0 + self.pad_x
        local iy = p.y0 + (h - self.icon_size) / 2
        if surf then
            if is_active then
                cairo.draw_surface_tinted(cr, surf, ix, iy,
                    self.icon_size, self.icon_size,
                    accent[1], accent[2], accent[3])
            elseif p.color then
                cairo.draw_surface_tinted(cr, surf, ix, iy,
                    self.icon_size, self.icon_size,
                    p.color[1], p.color[2], p.color[3])
            else
                cairo.draw_surface(cr, surf, ix, iy,
                    self.icon_size, self.icon_size)
            end
        end

        -- Label: solo si hay ancho suficiente (hover_t > ~0.5).
        -- El alpha sube con hover_t para un fade limpio.
        if p.hover_t > 0.01 then
            local tx = ix + self.icon_size + self.gap_icon
            local ty = p.y0 + (h - 12) / 2
            local fr, fg_, fb
            if is_active then
                fr, fg_, fb = accent[1], accent[2], accent[3]
            else
                fr, fg_, fb = fg[1], fg[2], fg[3]
            end
            local alpha = math.min(1, p.hover_t * 1.5)
            pango.draw_text(cr, tx, ty, p.label, self.font,
                { r = fr, g = fg_, b = fb, a = alpha })
        end
    end
end

function PillBar:on_mouse_move(mx, my)
    local gx = self.x0 + mx
    local gy = self.y0 + my
    local hover = nil
    for _, p in ipairs(self.items) do
        if gx >= p.x0 and gx < p.x1 and gy >= p.y0 and gy < p.y1 then
            hover = p.id
            break
        end
    end
    self:set_hover(hover)
end

function PillBar:on_mouse_press(mx, my, button)
    if button ~= 1 then return end
    local gx = self.x0 + mx
    local gy = self.y0 + my
    for _, p in ipairs(self.items) do
        if gx >= p.x0 and gx < p.x1 and gy >= p.y0 and gy < p.y1 then
            if self.on_click then self.on_click(p.id) end
            return
        end
    end
end

function PillBar:getByXY(x, y)
    -- El hit es el widget completo. El handler on_mouse_press
    -- resuelve qué pill está debajo.
    if x >= self.x0 and x < self.x1 and y >= self.y0 and y < self.y1 then
        return self
    end
    return nil
end

return PillBar
