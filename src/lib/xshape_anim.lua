-- xshape_anim.lua: reveal de cortina con XShape, reutilizable.
-- Gate opcional: opts.gate.should("reveal", { app = opts.app }).
-- Si off, show()/hide() aplican la mascara final síncrona, sin timer.

local xcb = require("lib.xcb")
local ffi = require("ffi")
ffi.cdef[[int usleep(unsigned int usec);]]

local M = {}

local function build_rounded_rects(w, h, r, visible_h)
    if visible_h < 1 then return {} end
    r = math.min(r or 0, math.floor(h / 2), math.floor(w / 2))
    local y_start = h - visible_h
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
    local function flush_run(y_end)
        if prev_dx ~= nil then
            local rw = w - 2 * prev_dx
            if rw > 0 then
                rects[#rects + 1] = { prev_dx, run_y0, rw, y_end - run_y0 }
            end
        end
    end
    local y = y_start
    while y < h and y < r do
        local dx = dx_at(y)
        if dx ~= prev_dx then
            if prev_dx ~= nil then flush_run(y) end
            prev_dx, run_y0 = dx, y
        end
        y = y + 1
    end
    local flat_end = h - r - 1
    if y <= flat_end then
        if prev_dx ~= 0 then
            if prev_dx ~= nil then flush_run(y) end
            prev_dx, run_y0 = 0, y
        end
        y = flat_end + 1
    end
    while y < h do
        local dx = dx_at(y)
        if dx ~= prev_dx then
            if prev_dx ~= nil then flush_run(y) end
            prev_dx, run_y0 = dx, y
        end
        y = y + 1
    end
    if prev_dx ~= nil then flush_run(h) end
    return rects
end

function M.attach(opts)
    local srv = opts.srv
    local win = opts.win
    local w, h = opts.w, opts.h
    local radius = opts.radius or 12
    local ms = opts.ms or 240
    local steps = opts.steps or 16
    local gate = opts.gate
    local app  = opts.app

    local function reveal_allowed()
        if not gate then return true end
        local ok, r = pcall(gate.should, "reveal", { app = app })
        if not ok then return true end
        return r and true or false
    end

    local self = {
        win = win, w = w, h = h, radius = radius,
        ms = ms, steps = steps,
        current = 0, target = 0, last = -1,
    }

    local function apply(visible_h, input_too)
        if not win or win.destroyed then return end
        if visible_h == self.last and not input_too then return end
        self.last = visible_h
        local rects = build_rounded_rects(w, h, radius, visible_h)
        xcb.shape_rectangles(srv.conn, win.id, rects, { kind = xcb.SHAPE_KIND.Bounding })
        if input_too then
            xcb.shape_rectangles(srv.conn, win.id, rects, { kind = xcb.SHAPE_KIND.Input })
        end
        xcb.flush(srv.conn)
    end

    function self:reset()
        self.current = 0
        self.target = 0
        self.last = -1
        apply(0, true)
    end

    function self:snap(to, on_done)
        if self._timer then self._timer:cancel(); self._timer = nil end
        self.current = to
        self.target = to
        self.last = -1
        local vis = (to >= 1) and h or 0
        apply(vis, true)
        if on_done then pcall(on_done, to) end
    end

    function self:animate(to, on_done)
        if self.target == to and self.current == to then
            if on_done then on_done(to) end
            return
        end
        if not reveal_allowed() then
            self:snap(to, on_done)
            return
        end
        if self._timer then self._timer:cancel(); self._timer = nil end
        local from = self.current
        self.target = to
        local step_ms = math.max(1, math.floor(ms / steps))
        local i = 0
        self._timer = srv:add_timer(step_ms, function()
            i = i + 1
            local t = i / steps
            if t > 1 then t = 1 end
            local e = t * t * (3 - 2 * t)
            self.current = from + (to - from) * e
            local vis = math.floor(self.current * h + 0.5)
            apply(vis, i == steps)
            if i >= steps then
                if self._timer then self._timer:cancel(); self._timer = nil end
                self.current = to
                if on_done then on_done(to) end
            end
        end)
    end

    function self:show(on_done)
        if self.target == 1 and self.current == 1 then
            if on_done then on_done(1) end
            return
        end
        self:animate(1, on_done)
    end

    function self:hide(on_done)
        if self.target == 0 and self.current == 0 then
            if on_done then on_done(0) end
            return
        end
        self:animate(0, on_done)
    end

    function self:visible()
        return self.target == 1
    end

    self:reset()
    return self
end

return M
