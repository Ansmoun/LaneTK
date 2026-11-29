local Area  = require("lib.area")
local cairo = require("lib.cairo")
local pango = require("lib.pango")

local Button = setmetatable({}, { __index = Area })
Button.__index = Button

-- opts:
--   text            : etiqueta
--   font            : fuente Pango
--   padding_x       : espacio horizontal interno (default 16)
--   padding_y       : espacio vertical interno   (default 8)
--   corner_radius   : radio de las esquinas      (default 6)
--   color_normal    : {r,g,b} fondo normal       (default gris oscuro)
--   color_hover     : {r,g,b} fondo con hover
--   color_pressed   : {r,g,b} fondo pulsado
--   color_border    : {r,g,b} color del borde
--   color_text      : {r,g,b} color del texto
--   on_click        : function(self, button)
--   on_hover        : function(self, hover_bool)
--   on_press        : function(self, pressed_bool)
function Button.new(opts)
    opts = opts or {}
    local self = setmetatable(Area.new(opts), Button)
    self._hover_visual  = true
    self._pressed_visual = true

    self.text          = opts.text or "Button"
    self.font          = opts.font or "DejaVu Sans Bold 12"
    self.padding_x     = opts.padding_x or 16
    self.padding_y     = opts.padding_y or 8
    self.corner_radius = opts.corner_radius or 6
    self.flat          = opts.flat or false

    if self.flat then
        self.color_normal  = opts.color_normal  or { 0, 0, 0 }
        self.color_hover   = opts.color_hover   or { 0.28, 0.28, 0.36 }
        self.color_pressed = opts.color_pressed or { 0.14, 0.14, 0.20 }
        self.color_border  = nil
        self.color_text    = opts.color_text    or { 0.95, 0.95, 0.95 }
    else
        self.color_normal  = opts.color_normal  or { 0.20, 0.20, 0.26 }
        self.color_hover   = opts.color_hover   or { 0.28, 0.28, 0.36 }
        self.color_pressed = opts.color_pressed or { 0.14, 0.14, 0.20 }
        self.color_border  = opts.color_border  or { 0.45, 0.45, 0.55 }
        self.color_text    = opts.color_text    or { 0.95, 0.95, 0.95 }
    end

    -- Icono opcional a la izquierda del texto. El icono se tiñe
    -- con color_text en draw(). No interactúa con hover/press.
    self.icon_surface = opts.icon_surface
    self.icon_size    = opts.icon_size or 12
    self.icon_gap     = opts.icon_gap  or 6

    self.text_w, self.text_h = pango.measure(self.text, self.font)
    local icon_w = self.icon_surface and (self.icon_size + self.icon_gap) or 0
    self.min_w = icon_w + self.text_w + self.padding_x * 2
    self.min_h = self.text_h + self.padding_y * 2
    if self.icon_surface and self.icon_size + self.padding_y * 2 > self.min_h then
        self.min_h = self.icon_size + self.padding_y * 2
    end
    self.max_w = self.min_w
    self.max_h = self.min_h

    return self
end

-- Permite cambiar los colores en runtime. Acepta una tabla con
-- los mismos nombres que las opts del constructor (normal, hover,
-- pressed, border, text). Solo actualiza las claves presentes.
function Button:set_colors(colors)
    if type(colors) ~= "table" then return end
    if colors.normal  then self.color_normal  = colors.normal  end
    if colors.hover   then self.color_hover   = colors.hover   end
    if colors.pressed then
        self.color_pressed = colors.pressed
    elseif colors.normal then
        -- Si el consumidor cambio el normal pero no el pressed,
        -- mantenerlos coherentes. Sin esto, un click sobre una
        -- pill recien activada pintaba con el pressed viejo
        -- (oscuro) hasta el siguiente redraw completo.
        self.color_pressed = colors.normal
    end
    if colors.border  then self.color_border  = colors.border  end
    if colors.text    then self.color_text    = colors.text    end
    self:damage()
end

function Button:set_text(text)
    self.text = text
    self.text_w, self.text_h = pango.measure(self.text, self.font)
    local icon_w = self.icon_surface and (self.icon_size + self.icon_gap) or 0
    self.min_w = icon_w + self.text_w + self.padding_x * 2
    self.min_h = self.text_h + self.padding_y * 2
    if self.icon_surface and self.icon_size + self.padding_y * 2 > self.min_h then
        self.min_h = self.icon_size + self.padding_y * 2
    end
    self.max_w = self.min_w
    self.max_h = self.min_h
    self:damage()
end

function Button:draw(cr)
    local x, y = self.x0, self.y0
    local w, h = self:getWidth(), self:getHeight()

    local bg = nil
    if self.pressed then
        bg = self.color_pressed
    elseif self.hover then
        bg = self.color_hover
    elseif not self.flat then
        bg = self.color_normal
    elseif self.color_normal
       and not (self.color_normal[1] == 0
            and self.color_normal[2] == 0
            and self.color_normal[3] == 0) then
        -- flat=true pero el consumidor paso un color_normal no-negro
        -- (no el sentinel {0,0,0}): pintar fondo.
        bg = self.color_normal
    end

    if bg then
        cairo.set_rgb(cr, bg[1], bg[2], bg[3])
        cairo.rounded_rect(cr, x, y, w, h, self.corner_radius)
        cairo.fill(cr)
    end

    if self.color_border then
        local b = self.color_border
        cairo.set_rgb(cr, b[1], b[2], b[3])
        cairo.set_line_width(cr, 1)
        cairo.rounded_rect(cr, x + 0.5, y + 0.5, w - 1, h - 1, self.corner_radius)
        cairo.stroke(cr)
    end

    local c = self.color_text
    local text_rgb = { r = c[1], g = c[2], b = c[3] }

    -- (icono + texto) centrado como bloque. Sin icono es el caso
    -- previo (texto centrado solo).
    if self.icon_surface then
        local icon_w   = self.icon_size
        local icon_gap = self.icon_gap
        local total_w  = icon_w + icon_gap + self.text_w
        local ix = x + (w - total_w) / 2
        local iy = y + (h - self.icon_size) / 2
        require("lib.cairo").draw_surface_tinted(cr, self.icon_surface,
            ix, iy, self.icon_size, self.icon_size,
            c[1], c[2], c[3])
        local tx = ix + icon_w + icon_gap
        local ty = y + (h - self.text_h) / 2
        pango.draw_text(cr, tx, ty, self.text, self.font, text_rgb)
    else
        local tx = x + (w - self.text_w) / 2
        local ty = y + (h - self.text_h) / 2
        pango.draw_text(cr, tx, ty, self.text, self.font, text_rgb)
    end
end

return Button
