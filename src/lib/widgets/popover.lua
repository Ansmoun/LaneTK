-- Popover: ventana flotante ligera, anclada a una posición de pantalla.
-- Cierra con click fuera, Esc, o self:close().
--
-- Uso:
--   local Popover = require("lib.widgets.popover")
--   Popover.show(srv, {
--       theme    = T,
--       x = <abs_x>, y = <abs_y>,          -- esquina sup-izq deseada
--       width = 260, height = 200,
--       anchor   = "top"|"bottom",         -- ajuste si no cabe (opcional)
--       build    = function(cw, ch)        -- devuelve widget raíz
--           return W.Group.new { ... }
--       end,
--       on_close = function() ... end,     -- opcional
--   })

local Window = require("lib.window")
local xcb    = require("lib.xcb")
local cairo  = require("lib.cairo")
local log    = require("lib.log")

local M = {}

-- Aproxima un rect redondeado w*h (radio r) con runs verticales.
local function rounded_rects(w, h, r)
    r = math.min(r or 0, math.floor(h / 2), math.floor(w / 2))
    if r <= 0 then return { { 0, 0, w, h } } end
    local r2 = r * r
    local rects = {}
    local function dx_at(y)
        local dx = 0
        if y < r then
            local dy = r - y - 0.5
            local sq = r2 - dy * dy
            if sq > 0 then dx = r - math.floor(math.sqrt(sq) + 0.5) end
        elseif y >= h - r then
            local dy = y - (h - r) + 0.5
            local sq = r2 - dy * dy
            if sq > 0 then dx = r - math.floor(math.sqrt(sq) + 0.5) end
        end
        if dx < 0 then dx = 0 end
        return dx
    end
    local prev_dx, run_y0 = nil, nil
    local function flush(y_end)
        if prev_dx ~= nil then
            local rw = w - 2 * prev_dx
            if rw > 0 then
                rects[#rects + 1] = { prev_dx, run_y0, rw, y_end - run_y0 }
            end
        end
    end
    local y = 0
    while y < h and y < r do
        local dx = dx_at(y)
        if dx ~= prev_dx then
            if prev_dx ~= nil then flush(y) end
            prev_dx, run_y0 = dx, y
        end
        y = y + 1
    end
    local flat_end = h - r - 1
    if y <= flat_end then
        if prev_dx ~= 0 then
            if prev_dx ~= nil then flush(y) end
            prev_dx, run_y0 = 0, y
        end
        y = flat_end + 1
    end
    while y < h do
        local dx = dx_at(y)
        if dx ~= prev_dx then
            if prev_dx ~= nil then flush(y) end
            prev_dx, run_y0 = dx, y
        end
        y = y + 1
    end
    if prev_dx ~= nil then flush(h) end
    return rects
end

local function apply_rounded_mask(srv, win, radius)
    if not win or win.destroyed or not srv then return end
    local ok, err = pcall(function()
        local rects = rounded_rects(win.width, win.height, radius)
        xcb.shape_rectangles(srv.conn, win.id, rects,
            { kind = xcb.SHAPE_KIND.Bounding })
        xcb.shape_rectangles(srv.conn, win.id, rects,
            { kind = xcb.SHAPE_KIND.Input })
        xcb.flush(srv.conn)
    end)
    if not ok then log.warn("popover", "mask: %s", tostring(err)) end
end

local Popover = {}
Popover.__index = Popover

function Popover.new(srv, opts)
    local self = setmetatable({}, Popover)
    self.srv = srv
    self.opts = opts or {}
    self.win = nil
    return self
end

function Popover:close()
    if self.win and not self.win.destroyed then
        pcall(function() xcb.ungrab_pointer(self.srv.conn) end)
        local ok = false
        if type(self.win.destroy) == "function" then
            ok = pcall(self.win.destroy, self.win)
        elseif type(self.win.shutdown) == "function" then
            ok = pcall(self.win.shutdown, self.win)
        end
        if not ok then
            pcall(function() xcb.destroy_window(self.srv.conn, self.win.id) end)
        end
        pcall(function() xcb.flush(self.srv.conn) end)
    end
    self.win = nil
    if self.opts.on_close then
        local ok, err = pcall(self.opts.on_close)
        if not ok then log.warn("popover", "on_close: %s", tostring(err)) end
    end
end

function Popover:show()
    if self.win and not self.win.destroyed then self:close() end

    local w = self.opts.width  or 240
    local h = self.opts.height or 120
    local inset = self.opts.edge_inset or 0
    local x, y
    local RADIUS = self.opts.radius or 8

    local anchor = self.opts.anchor
    if anchor and anchor.window then
        -- Anclar al widget: arriba o abajo, centrado horizontal.
        local side = self.opts.side or "above"
        local gap  = self.opts.gap  or 3
        local awin = anchor.window
        local ax = awin.x + anchor.x0
        local ay = awin.y + anchor.y0
        local aw = anchor:getWidth()
        local ah = anchor:getHeight()
        x = ax + math.floor((aw - w) / 2)
        if side == "above" then
            y = ay - h - gap
        else
            y = ay + ah + gap
        end
        -- clamp al bounding box de todos los monitores
        local list = require("lib.screens").list()
        local minx, miny = math.huge, math.huge
        local maxx, maxy = -math.huge, -math.huge
        for _, m in ipairs(list or {}) do
            local mx = m.x or 0
            local my = m.y or 0
            local mw = m.w or m.width  or m.width_in_pixels  or 0
            local mh = m.h or m.height or m.height_in_pixels or 0
            if mw > 0 and mh > 0 then
                if mx     < minx then minx = mx     end
                if my     < miny then miny = my     end
                if mx+mw  > maxx then maxx = mx+mw  end
                if my+mh  > maxy then maxy = my+mh  end
            end
        end
        if minx ~= math.huge then
            if x     < minx + inset then x = minx + inset     end
            if y     < miny + inset then y = miny + inset     end
            if x+w   > maxx - inset then x = maxx - w - inset end
            if y+h   > maxy - inset then y = maxy - h - inset end
        end
    else
        -- modo legado x/y sueltos (con clamp)
        x = self.opts.x or 0
        y = self.opts.y or 0
        local list = require("lib.screens").list()
        local minx, miny = math.huge, math.huge
        local maxx, maxy = -math.huge, -math.huge
        for _, m in ipairs(list or {}) do
            local mx = m.x or 0
            local my = m.y or 0
            local mw = m.w or m.width  or 0
            local mh = m.h or m.height or 0
            if mw > 0 and mh > 0 then
                if mx     < minx then minx = mx     end
                if my     < miny then miny = my     end
                if mx+mw  > maxx then maxx = mx+mw  end
                if my+mh  > maxy then maxy = my+mh  end
            end
        end
        if minx ~= math.huge then
            if x     < minx + inset then x = minx + inset     end
            if y     < miny + inset then y = miny + inset     end
            if x+w   > maxx - inset then x = maxx - w - inset end
            if y+h   > maxy - inset then y = maxy - h - inset end
        end
    end

    local this = self
    self.win = Window.new(self.srv, {
        kind = "menu",
        override_redirect = true,
        x = x, y = y, width = w, height = h,
        backing_store = 2,
        title = "popover",
        on_draw = function(cr, cw, ch)
            local T = this.opts.theme
            if not T then return end
            local bg  = T.bg_card_rgb or T.bg_rgb or { 0.1, 0.1, 0.1 }
            local sep = T.separator_rgb or { 0.3, 0.3, 0.3 }
            cairo.set_rgb(cr, bg[1], bg[2], bg[3])
            cairo.rounded_rect(cr, 0, 0, cw, ch, RADIUS)
            cairo.fill(cr)
            cairo.set_rgb(cr, sep[1], sep[2], sep[3])
            cairo.set_line_width(cr, 1)
            cairo.rounded_rect(cr, 0.5, 0.5, cw - 1, ch - 1,
                math.max(0, RADIUS - 0.5))
            cairo.stroke(cr)
        end,
        on_key = function(key)
            if key.pressed and key.name == "Escape" then this:close() end
        end,
        on_mouse = function(mx, my, button)
            if button == 1 then this:close() end
        end,
    })
    apply_rounded_mask(self.srv, self.win, RADIUS)

    if self.opts.build then
        local root = self.opts.build(w, h)
        if root then self.win:set_root(root) end
    end
    self.win:damage_all()
    self.win:draw()
    -- Sin grab_pointer: el click al icono cierra el popover por
    -- el mismo callback (toggle en M.bat). Cierra también con Esc.
    return self
end
function M.new(srv, opts) return Popover.new(srv, opts) end
function M.show(srv, opts) return Popover.new(srv, opts):show() end

return M
