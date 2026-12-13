-- textarea.lua: área de texto multi-línea editable.
--
-- Base para el editor de texto del entorno (lane-edit). Modelo por
-- líneas (array de strings), cursor (línea, byte-col), sin selección:
-- lo mínimo y correcto. Colores por opts o tokens del tema via theme
-- (hex) como el resto de widgets.
--
-- opts:
--   text, font, padding, visible_lines
--   color_bg, color_border, color_text, color_cursor (hex strings)
--   on_change(text)
--
-- API: set_text/get_text, insert_char, backspace, delete, newline,
-- move_left/right/home_end_line, move_up/down, search_next(pattern),
-- on_key(key), on_mouse_press(x,y,btn).

local Area  = require("lib.area")
local cairo = require("lib.cairo")
local pango = require("lib.pango")
local G     = require("lib.helpers.graphics")

local TextArea = setmetatable({}, { __index = Area })
TextArea.__index = TextArea

local function h2rgb(T, key, fallback)
    local hex = (T and T[key]) or fallback
    local r, g, b = G.hex_to_rgba(hex)
    return r and { r, g, b } or { 0.1, 0.1, 0.1 }
end

function TextArea.new(opts)
    opts = opts or {}
    local self = setmetatable(Area.new(opts), TextArea)
    self.theme  = opts.theme
    self.font   = opts.font or "DejaVu Sans Mono 11"
    self.padding = opts.padding or 8

    local _, lh = pango.measure("Mg", self.font)
    self.line_height = (lh and lh > 0) and lh or 16

    self.visible_lines = opts.visible_lines or 12
    self.min_width  = opts.min_width  or 200
    self.min_height = self.line_height * self.visible_lines + self.padding * 2

    self.color_bg     = h2rgb(opts, "color_bg", nil) -- nil => usa theme abajo
    if not opts.color_bg and self.theme then
        self.color_bg = h2rgb(self.theme, "bg_card", "#282828")
    end
    self.color_border = opts.color_border or (self.theme and self.theme.separator) or "#3c3836"
    local r, g, b = G.hex_to_rgba(self.color_border)
    self.color_border_rgb = r and { r, g, b } or { 0.24, 0.22, 0.21 }
    self.color_text = opts.color_text or (self.theme and (self.theme.fg_normal or self.theme.fg)) or "#ebdbb2"
    r, g, b = G.hex_to_rgba(self.color_text)
    self.color_text_rgb = r and { r, g, b } or { 0.92, 0.86, 0.70 }
    r, g, b = G.hex_to_rgba(opts.color_cursor or "#fabd2f")
    self.color_cursor_rgb = r and { r, g, b } or { 0.98, 0.74, 0.18 }

    self:set_text(opts.text or "")
    self.focused = opts.focused or false
    self.on_change = opts.on_change
    return self
end

function TextArea:set_text(text)
    self.lines = {}
    -- Solo \n como separador (los \r se dejan; el editor es básico).
    for line in (text .. "\n"):gmatch("([^\n]*)\n") do
        self.lines[#self.lines + 1] = line
    end
    if #self.lines == 0 then self.lines[1] = "" end
    self.cur_l = 1
    self.cur_c = 1        -- byte offset 1-based dentro de la línea
    self.top_line = 1     -- primera línea visible (scroll básico)
    self._last_match = nil
    self:damage()
end

function TextArea:get_text()
    return table.concat(self.lines, "\n")
end

local function line_len(l) return #l end

function TextArea:_clamp_cursor()
    local L = self.lines[self.cur_l]
    if not L then self.cur_l = #self.lines; self.cur_c = 1; return end
    if self.cur_c < 1 then self.cur_c = 1 end
    if self.cur_c > line_len(L) + 1 then self.cur_c = line_len(L) + 1 end
end

-- Retrocede un carácter UTF-8 dentro de s desde pos (1-based byte).
local function prev_char_start(s, pos)
    if pos <= 1 then return nil end
    local start = pos
    while start > 1 do
        local b = s:byte(start - 1)
        if b < 128 or b >= 194 then break end
        start = start - 1
    end
    return start - 1
end

local function next_char_end(s, pos)
    if pos > #s then return nil end
    local _, e = s:find("^()[%z\1-\127\194-\244][\128-\191]*", pos)
    if not e then return nil end
    return e + 1
end

function TextArea:insert_char(ch)
    local L = self.lines[self.cur_l]
    self.lines[self.cur_l] = L:sub(1, self.cur_c - 1) .. ch .. L:sub(self.cur_c)
    self.cur_c = self.cur_c + #ch
    self:_changed()
end

function TextArea:backspace()
    local L = self.lines[self.cur_l]
    if self.cur_c > 1 then
        local start = prev_char_start(L, self.cur_c) or 1
        self.lines[self.cur_l] = L:sub(1, start - 1) .. L:sub(self.cur_c)
        self.cur_c = start
        self:_changed()
    elseif self.cur_l > 1 then
        -- Une con la línea anterior.
        local prev = self.lines[self.cur_l - 1]
        self.cur_c = #prev + 1
        self.lines[self.cur_l - 1] = prev .. L
        table.remove(self.lines, self.cur_l)
        self.cur_l = self.cur_l - 1
        self:_changed()
    end
end

function TextArea:delete()
    local L = self.lines[self.cur_l]
    if self.cur_c <= line_len(L) then
        local e = next_char_end(L, self.cur_c) or (line_len(L) + 1)
        self.lines[self.cur_l] = L:sub(1, self.cur_c - 1) .. L:sub(e)
        self:_changed()
    elseif self.cur_l < #self.lines then
        self.lines[self.cur_l] = L .. self.lines[self.cur_l + 1]
        table.remove(self.lines, self.cur_l + 1)
        self:_changed()
    end
end

function TextArea:newline()
    local L = self.lines[self.cur_l]
    self.lines[self.cur_l] = L:sub(1, self.cur_c - 1)
    table.insert(self.lines, self.cur_l + 1, L:sub(self.cur_c))
    self.cur_l = self.cur_l + 1
    self.cur_c = 1
    self:_changed()
end

function TextArea:move_left()
    if self.cur_c > 1 then
        self.cur_c = prev_char_start(self.lines[self.cur_l], self.cur_c) or 1
    elseif self.cur_l > 1 then
        self.cur_l = self.cur_l - 1
        self.cur_c = line_len(self.lines[self.cur_l]) + 1
    end
    self._target_col = nil
    self:_changed(false)
end

function TextArea:move_right()
    local L = self.lines[self.cur_l]
    if self.cur_c <= line_len(L) then
        self.cur_c = next_char_end(L, self.cur_c) or (line_len(L) + 1)
    elseif self.cur_l < #self.lines then
        self.cur_l = self.cur_l + 1
        self.cur_c = 1
    end
    self._target_col = nil
    self:_changed(false)
end

function TextArea:move_up()
    if self.cur_l > 1 then
        self:_move_vertical(self.cur_l - 1)
    end
end

function TextArea:move_down()
    if self.cur_l < #self.lines then
        self:_move_vertical(self.cur_l + 1)
    end
end

function TextArea:_move_vertical(new_l)
    local target = self._target_col or self.cur_c
    self.cur_l = new_l
    self.cur_c = math.min(target, line_len(self.lines[new_l]) + 1)
    self._target_col = target
    self:_changed(false)
end

function TextArea:move_home()
    self.cur_c = 1; self._target_col = nil; self:_changed(false)
end

function TextArea:move_end()
    self.cur_c = line_len(self.lines[self.cur_l]) + 1
    self._target_col = nil
    self:_changed(false)
end

-- Busca la siguiente aparición de pattern (Lua pattern) después del
-- cursor (y con wrap). Mueve el cursor si lo encuentra. Devuelve
-- encontrado(bool), line, col.
function TextArea:search_next(pattern)
    if not pattern or pattern == "" then return false end
    local n = #self.lines
    local last = self._last_match
    for i = 0, n - 1 do
        local l = ((self.cur_l - 1 + i) % n) + 1
        local from = (l == self.cur_l) and self.cur_c or 1
        -- Si el candidato cae sobre el último match ya devuelto,
        -- busca a partir de ahí (avance) o más adelante.
        if last and l == last.l and from <= last.c then
            from = last.c + 1
        end
        local s, e = self.lines[l]:find(pattern, from, true)
        if s and last and l == last.l and s == last.c then
            s = nil
        end
        if s then
            self.cur_l = l
            self.cur_c = s
            self._target_col = nil
            self._last_match = { l = l, c = s }
            self:_ensure_visible()
            self:_changed(false)
            return true, l, s
        end
    end
    self._last_match = nil
    return false
end

function TextArea:_ensure_visible()
    local vis = self.visible_lines
    if self.cur_l < self.top_line then self.top_line = self.cur_l end
    if self.cur_l >= self.top_line + vis then
        self.top_line = self.cur_l - vis + 1
    end
end

function TextArea:_changed(notify)
    self:_ensure_visible()
    self:damage()
    if notify ~= false and self.on_change then
        self.on_change(self:get_text())
    end
end

function TextArea:on_mouse_press(mx, my, button)
    self.focused = true
    if button ~= 1 then return true end
    local rel_y = my - self.y0 - self.padding
    local l = self.top_line + math.floor(rel_y / self.line_height)
    l = math.max(1, math.min(#self.lines, l))
    local L = self.lines[l]
    local rel_x = mx - self.x0 - self.padding
    local c = 1
    -- Avanza por bytes midiendo el ancho del prefijo (aprox por char).
    local pos = 1
    while pos <= #L do
        local ne = next_char_end(L, pos) or (#L + 1)
        local w = pango.measure(L:sub(1, ne - 1), self.font)
        if w > rel_x then break end
        pos = ne
        c = pos
    end
    self.cur_l = l
    self.cur_c = c
    self._target_col = nil
    self:damage()
    return true
end

function TextArea:on_key(key)
    if not self.focused then return false end
    if not key.pressed then return false end
    local n = key.name
    if n == "Return" then self:newline(); return true
    elseif n == "BackSpace" then self:backspace(); return true
    elseif n == "Delete" then self:delete(); return true
    elseif n == "Left" then self:move_left(); return true
    elseif n == "Right" then self:move_right(); return true
    elseif n == "Up" then self:move_up(); return true
    elseif n == "Down" then self:move_down(); return true
    elseif n == "Home" then self:move_home(); return true
    elseif n == "End" then self:move_end(); return true
    end
    if key.text and #key.text > 0 and key.text:byte(1) >= 32 then
        self:insert_char(key.text)
        return true
    end
    return false
end

function TextArea:askMinMax(minw, minh, maxw, maxh)
    return math.max(minw, self.min_width),
           math.max(minh, self.min_height),
           maxw, maxh
end

function TextArea:draw(cr)
    local x, y = self.x0, self.y0
    local w, h = self:getWidth(), self:getHeight()

    cairo.set_rgb(cr, self.color_bg[1], self.color_bg[2], self.color_bg[3])
    cairo.rectangle(cr, x, y, w, h)
    cairo.fill(cr)
    cairo.set_rgb(cr, self.color_border_rgb[1], self.color_border_rgb[2], self.color_border_rgb[3])
    cairo.set_line_width(cr, 1)
    cairo.rectangle(cr, x + 0.5, y + 0.5, w - 1, h - 1)
    cairo.stroke(cr)

    local r, g, b = self.color_text_rgb[1], self.color_text_rgb[2], self.color_text_rgb[3]
    local vis = self.visible_lines
    for i = 0, vis - 1 do
        local li = self.top_line + i
        local L = self.lines[li]
        if not L then break end
        local ty = y + self.padding + i * self.line_height
        pango.draw_text(cr, x + self.padding, ty, L, self.font, { r = r, g = g, b = b })

        if li == self.cur_l and self.focused then
            local cw = pango.measure(L:sub(1, self.cur_c - 1), self.font)
            local cc = self.color_cursor_rgb
            cairo.set_rgb(cr, cc[1], cc[2], cc[3])
            cairo.rectangle(cr, x + self.padding + cw, ty, 2, self.line_height)
            cairo.fill(cr)
        end
    end
end

return TextArea
