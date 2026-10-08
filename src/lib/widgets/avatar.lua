-- Avatar: imagen circular del usuario con fallback a inicial.
--
-- opts:
--   path         : ruta a PNG (nil = fallback a inicial)
--   size         : diámetro en px (default 96)
--   initial      : letra a mostrar si no hay imagen (default "?")
--   accent_rgb   : {r,g,b} del anillo exterior (default azul win10)
--   bg_rgb       : {r,g,b} del fondo del fallback
--   ring_width   : grosor del anillo (default 2)
--   font_scale   : escala de la fuente del initial (default 0.42)

local Area  = require("lib.area")
local cairo = require("lib.cairo")
local pango = require("lib.pango")

local Avatar = setmetatable({}, { __index = Area })
Avatar.__index = Avatar

function Avatar.new(opts)
    opts = opts or {}
    local self = setmetatable(Area.new(opts), Avatar)
    self.size        = opts.size or 96
    self.initial     = (opts.initial or "?"):sub(1, 1):upper()
    self.accent_rgb  = opts.accent_rgb or { 0.0, 0.47, 0.83 }  -- win10 azul
    self.bg_rgb      = opts.bg_rgb     or { 0.14, 0.14, 0.16 }
    self.ring_width  = opts.ring_width or 2
    self.font_scale  = opts.font_scale or 0.42
    self.surface     = nil
    if opts.path then
        local s = cairo.load_png(opts.path)
        if s then self.surface = s end
    end
    self.min_w, self.max_w = self.size, self.size
    self.min_h, self.max_h = self.size, self.size
    return self
end

function Avatar:draw(cr)
    local s  = self.size
    local cx = self.x0 + s / 2
    local cy = self.y0 + s / 2
    local r  = s / 2 - self.ring_width

    -- Anillo exterior (accent).
    cairo.set_rgb(cr,
        self.accent_rgb[1], self.accent_rgb[2], self.accent_rgb[3])
    cairo.new_path(cr)
    cairo.arc(cr, cx, cy, r + self.ring_width, 0, 2 * math.pi)
    cairo.fill(cr)

    -- Interior (imagen o fallback), recortado circularmente.
    cairo.save(cr)
    cairo.new_path(cr)
    cairo.arc(cr, cx, cy, r - 1, 0, 2 * math.pi)
    cairo.clip(cr)

    if self.surface then
        local nw = cairo.surface_width(self.surface)
        local nh = cairo.surface_height(self.surface)
        if nw > 0 and nh > 0 then
            local target = (r - 1) * 2
            local scale  = math.max(target / nw, target / nh)
            local dw = nw * scale
            local dh = nh * scale
            cairo.draw_surface(cr, self.surface,
                cx - dw / 2, cy - dh / 2, dw, dh)
        end
    else
        cairo.set_rgb(cr,
            self.bg_rgb[1], self.bg_rgb[2], self.bg_rgb[3])
        cairo.new_path(cr)
        cairo.rectangle(cr, cx - r, cy - r, 2 * r, 2 * r)
        cairo.fill(cr)

        local px = math.floor(r * self.font_scale * 2)
        local font = "DejaVu Sans Bold " .. px
        local iw, ih = pango.measure(self.initial, font)
        pango.draw_text(cr, cx - iw / 2, cy - ih / 2, self.initial, font,
            { r = 0.95, g = 0.95, b = 0.95 })
    end
    cairo.restore(cr)
    cairo.new_path(cr)
end

return Avatar
