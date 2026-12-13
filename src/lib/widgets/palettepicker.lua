-- PalettePicker: lista vertical de paletas con swatches; una seleccionada.
-- Construido sobre Area + helpers de graphics; clic selecciona y avisa
-- por on_select(name). Los colores vienen de PALETTE_DIR/<name>.lua.
local Area    = require("lib.area")
local cairo   = require("lib.cairo")
local pango   = require("lib.pango")
local G       = require("lib.helpers.graphics")

local PalettePicker = setmetatable({}, { __index = Area })
PalettePicker.__index = PalettePicker

local _cache = {}
local function load_colors(dir, name)
    if not dir or not name then return nil end
    local key = dir .. "/" .. name
    if _cache[key] ~= nil then return _cache[key] or nil end
    local chunk = loadfile(key .. ".lua")
    if not chunk then _cache[key] = false; return nil end
    local ok, p = pcall(chunk)
    if not ok or not p or not p.colors then
        _cache[key] = false
        return nil
    end
    _cache[key] = p
    return p
end

local DEFAULT_KEYS = { "bg", "bg_card", "accent", "fg", "urgent" }

function PalettePicker.new(opts)
    opts = opts or {}
    local self = setmetatable(Area.new(opts), PalettePicker)
    self._hover_visual = true
    self.dir = opts.dir
    self.names = opts.names or {}
    self.keys = opts.keys or DEFAULT_KEYS
    self.selected = opts.selected
    self.opts = opts
    self.row_h = opts.row_h or 34
    self.swatch_h = opts.swatch_h or 18
    self.swatch_w = opts.swatch_w or 26
    self.gap = opts.gap or 2
    self.corner_radius = opts.corner_radius or 3
    self.theme = opts.theme or {}
    self.min_w, self.max_w = 140, 10000
    self.min_h = #self.names * self.row_h
    self.max_h = self.min_h
    return self
end

function PalettePicker:set_names(names)
    self.names = names or {}
    self.min_h = #self.names * self.row_h
    self.max_h = self.min_h
    self:damage()
end

function PalettePicker:set_selected(name)
    if self.selected == name then return end
    self.selected = name
    self:damage()
end

function PalettePicker:draw(cr)
    local T = self.theme
    local w = self:getWidth()
    local sw_total = #self.keys * self.swatch_w
        + (#self.keys - 1) * self.gap
    for i, name in ipairs(self.names) do
        local y = self.y0 + (i - 1) * self.row_h
        local sel = (name == self.selected)
        if sel then
            cairo.set_rgb(cr,
                T.bg_focus_rgb[1], T.bg_focus_rgb[2], T.bg_focus_rgb[3])
            cairo.rounded_rect(cr, self.x0, y + 1, w, self.row_h - 2, 6)
            cairo.fill(cr)
        end
        local p = load_colors(self.dir, name)
        if p then
            local sx = self.x0 + 4
            for ki, key in ipairs(self.keys) do
                local hex = (p.colors and p.colors[key])
                    or (p.semantic and p.semantic[key])
                if hex then
                    local r, g, b = G.hex_to_rgba(hex)
                    cairo.set_rgb(cr, r, g, b)
                    cairo.rounded_rect(cr, sx,
                        y + (self.row_h - self.swatch_h) / 2,
                        self.swatch_w, self.swatch_h, self.corner_radius)
                    cairo.fill(cr)
                end
                sx = sx + self.swatch_w + self.gap
            end
        end
        local fg = T.fg_rgb
        pango.draw_text(cr, self.x0 + sw_total + 14,
            y + (self.row_h - 15) / 2, name, "DejaVu Sans 11",
            { r = fg[1], g = fg[2], b = fg[3] })
    end
end

function PalettePicker:on_mouse_press(mx, my, button)
    if button ~= 1 then return end
    local i = math.floor(my / self.row_h) + 1
    local name = self.names[i]
    if name then
        self.selected = name
        self:damage()
        if self.opts.on_select then self.opts.on_select(name) end
    end
end

return PalettePicker
