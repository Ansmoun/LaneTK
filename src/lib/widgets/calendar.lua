-- Calendar: calendario mensual navegable, para popovers.
-- Área custom: dibuja con pango, sin hijos. Click en ◀/▶ navega mes.
local Area  = require("lib.area")
local cairo = require("lib.cairo")
local pango = require("lib.pango")
local G     = require("lib.helpers.graphics")

local Calendar = setmetatable({}, { __index = Area })
Calendar.__index = Calendar

local MONTHS = {
    "Enero", "Febrero", "Marzo", "Abril", "Mayo", "Junio",
    "Julio", "Agosto", "Septiembre", "Octubre", "Noviembre", "Diciembre"
}
local WEEKDAYS = { "L", "M", "X", "J", "V", "S", "D" }

local function days_in_month(y, m)
    local t = os.time { year = y, month = m + 1, day = 0 }
    return os.date("*t", t).day
end

local function first_dow_monday(y, m)
    local w = tonumber(os.date("%w", os.time { year = y, month = m, day = 1 }))
    return (w + 6) % 7
end

local function hex_rgb(hex, fallback)
    if not hex then return fallback end
    local r, g, b = G.hex_to_rgba(hex)
    return { r, g, b }
end

local function center_text(cr, text, font, cx, cy, col)
    local tw, th = pango.measure(text, font)
    local x = cx - tw / 2
    local y = cy - th / 2 + th * 0.33
    pango.draw_text(cr, x, y, text, font,
        { r = col[1], g = col[2], b = col[3] })
end

function Calendar.new(opts)
    opts = opts or {}
    local self = setmetatable(Area.new(opts), Calendar)
    self.theme     = opts.theme or {}
    self.cell_w    = opts.cell_w    or 36
    self.cell_h    = opts.cell_h    or 26
    self.header_h  = opts.header_h  or 30
    self.weekday_h = opts.weekday_h or 22
    self.pad       = opts.pad       or 14
    local now = os.date("*t")
    self.today = { year = now.year, month = now.month, day = now.day }
    self.view_year  = self.today.year
    self.view_month = self.today.month
    self.width  = self.cell_w * 7 + self.pad * 2
    self.height = self.header_h + self.weekday_h + self.cell_h * 6 + self.pad * 2
    self.min_w, self.max_w = self.width, self.width
    self.min_h, self.max_h = self.height, self.height
    return self
end

function Calendar:prev_month()
    self.view_month = self.view_month - 1
    if self.view_month < 1 then
        self.view_month = 12
        self.view_year = self.view_year - 1
    end
    self:damage()
    if self.window then self.window:damage_all() end
end

function Calendar:next_month()
    self.view_month = self.view_month + 1
    if self.view_month > 12 then
        self.view_month = 1
        self.view_year = self.view_year + 1
    end
    self:damage()
    if self.window then self.window:damage_all() end
end

function Calendar:on_mouse_press(mx, my, button)
    if button ~= 1 then return end
    if my < self.pad or my >= self.pad + self.header_h then return end
    if mx < self.pad + 28 then
        self:prev_month()
    elseif mx > self.width - self.pad - 28 then
        self:next_month()
    end
end

function Calendar:draw(cr)
    local T = self.theme
    local pad = self.pad
    local cw, ch = self.cell_w, self.cell_h
    local header_h, wd_h = self.header_h, self.weekday_h

    local accent = T.accent_rgb    or { 0.8, 0.6, 0.2 }
    local fg     = T.fg_rgb        or { 0.9, 0.9, 0.9 }
    local muted  = T.muted_rgb     or { 0.5, 0.5, 0.5 }
    local sep    = T.separator_rgb or { 0.3, 0.3, 0.3 }
    local on_col = hex_rgb(T.text_on_color, { 0.1, 0.1, 0.1 })

    local x0, y0 = self.x0, self.y0

    local hy = y0 + pad + header_h / 2
    local month_name = MONTHS[self.view_month] .. " " .. tostring(self.view_year)
    center_text(cr, month_name, "DejaVu Sans Bold 13",
        x0 + self.width / 2, hy, fg)
    center_text(cr, "\u{25C0}", "DejaVu Sans Bold 11",
        x0 + pad + 14, hy, muted)
    center_text(cr, "\u{25B6}", "DejaVu Sans Bold 11",
        x0 + self.width - pad - 14, hy, muted)

    -- Separador bajo el header
    cairo.set_rgb(cr, sep[1], sep[2], sep[3])
    cairo.rectangle(cr, x0 + pad, y0 + pad + header_h - 0.5,
                    self.width - pad * 2, 1)
    cairo.fill(cr)

    local wd_y = y0 + pad + header_h + wd_h / 2
    for i = 1, 7 do
        local cx = x0 + pad + (i - 1) * cw + cw / 2
        center_text(cr, WEEKDAYS[i], "DejaVu Sans Bold 10", cx, wd_y, muted)
    end

    local grid_y0 = y0 + pad + header_h + wd_h
    -- Separador bajo los días de la semana
    cairo.set_rgb(cr, sep[1], sep[2], sep[3])
    cairo.rectangle(cr, x0 + pad, grid_y0 - 0.5,
                    self.width - pad * 2, 1)
    cairo.fill(cr)

    local first_dow = first_dow_monday(self.view_year, self.view_month)
    local dim = days_in_month(self.view_year, self.view_month)
    local prev_m = self.view_month - 1
    local prev_y = self.view_year
    if prev_m < 1 then prev_m = 12; prev_y = prev_y - 1 end
    local prev_dim = days_in_month(prev_y, prev_m)
    local is_today_month = (self.today.year == self.view_year
                            and self.today.month == self.view_month)

    for i = 0, 41 do
        local col = i % 7
        local row = math.floor(i / 7)
        local cx = x0 + pad + col * cw + cw / 2
        local cy = grid_y0 + row * ch + ch / 2

        local day_num, color, in_month
        if i < first_dow then
            day_num = prev_dim - first_dow + i + 1
            color = muted
        elseif i - first_dow + 1 > dim then
            day_num = i - first_dow - dim + 1
            color = muted
        else
            day_num = i - first_dow + 1
            color = fg
            in_month = true
        end

        if in_month and is_today_month and day_num == self.today.day then
            cairo.set_rgb(cr, accent[1], accent[2], accent[3])
            local bx = x0 + pad + col * cw + 3
            local by = grid_y0 + row * ch + 2
            cairo.rounded_rect(cr, bx, by, cw - 6, ch - 4, 6)
            cairo.fill(cr)
            color = on_col
        end

        center_text(cr, tostring(day_num), "DejaVu Sans 11", cx, cy, color)
    end
end

return Calendar
