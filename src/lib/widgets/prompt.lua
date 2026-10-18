-- W.Prompt — modal para pedir texto (contraseñas, rutas, nombres).
-- Basado en lane-android/src/tabs/_prompt.lua, promovido a widget
-- para reuso entre apps.
--
-- Uso:
--   local P = require("lib.widgets.prompt")
--   local p = P.new(srv, parent_win, theme)
--   p:show {
--     title = "Contraseña",
--     mask = true,
--     on_submit = function(text) ... end,
--     on_cancel = function() ... end,
--   }
--
-- Usa kind="dialog" (top-level normal). El WM le da foco, y los
-- key events llegan al TextInput. Con kind="menu" (override) el
-- WM no le da foco y el input queda mudo.

local Window   = require("lib.window")
local Text     = require("lib.widgets.text")
local TextInput = require("lib.widgets.textinput")
local Group    = require("lib.widgets.group")
local cairo    = require("lib.cairo")
local xcb      = require("lib.xcb")

local M = {}

local Prompt = {}
Prompt.__index = Prompt

function M.new(srv, parent_win, theme)
  local self = setmetatable({}, Prompt)
  self.srv = srv
  self.parent_win = parent_win
  self.theme = theme
  self.win = nil
  self.input = nil
  return self
end

function Prompt:show(opts)
  opts = opts or {}
  if self.win then self:close() end
  local T = self.theme

  local title = Text.new {
    text = opts.title or "Entrada",
    font = "DejaVu Sans Bold 12",
    align = "center", valign = "center",
    r = T.fg_rgb[1], g = T.fg_rgb[2], b = T.fg_rgb[3],
  }

  -- Icono ojo (solo si mask): va como right_widget del TextInput,
  -- adentro del textbox. Los dos SVG (abierto/cerrado) se cargan
  -- una sola vez; el toggle solo swap la surface.
  local input  -- forward decl: on_click de eye_icon lo cierra
  local eye_icon = nil
  if opts.mask ~= false then
    local function icon_svg_path(name)
      local dirs = {}
      local tk = os.getenv("LANETK_DIR")
      if tk and tk ~= "" then
        dirs[#dirs+1] = tk .. "/icons-src/awesome/tabs/" .. name
      end
      dirs[#dirs+1] = (os.getenv("HOME") or "") ..
        "/proyectos/lanetk/icons-src/awesome/tabs/" .. name
      dirs[#dirs+1] = "/opt/lanetk/icons-src/awesome/tabs/" .. name
      for _, pp in ipairs(dirs) do
        local f = io.open(pp, "r")
        if f then f:close(); return pp end
      end
      return nil
    end
    local svg = require("lib.svg")
    local p_closed = icon_svg_path("eye-off.svg")
    local p_open   = icon_svg_path("eye.svg")
    local s_closed = p_closed and svg.load(p_closed, 18, 18) or nil
    local s_open   = p_open   and svg.load(p_open,   18, 18) or nil
    eye_icon = require("lib.widgets.icon").new {
      surface = s_closed,
      width   = 18, height = 18,
      color   = T.muted_rgb,
      on_click = function()
        input.mask = not input.mask
        eye_icon.surface = input.mask and s_closed or s_open
        input:damage()
      end,
    }
  end

  input = TextInput.new {
    text  = "",
    font  = "DejaVu Sans 12",
    padding_x = 10, padding_y = 6,
    mask  = opts.mask ~= false,
    color_bg     = T.bg_card,
    color_border = T.separator,
    color_text   = T.fg_rgb,
    color_cursor = T.accent_rgb,
    corner_radius = 4,
    right_widget       = eye_icon,
    right_widget_width = 22,
    right_widget_gap   = 4,
    on_submit = function(text)
      local cb = opts.on_submit
      self:close()
      if cb then cb(text) end
    end,
    on_cancel = function()
      local cb = opts.on_cancel
      self:close()
      if cb then cb() end
    end,
  }
  self.input = input

  local hint = Text.new {
    text = opts.hint or "Enter para confirmar · Esc para cancelar",
    font = "DejaVu Sans 9",
    align = "center", valign = "center",
    r = T.muted_rgb[1], g = T.muted_rgb[2], b = T.muted_rgb[3],
  }

  local content = Group.new {
    orientation = "vertical", spacing = 12, padding = 20,
    children = {
      { widget = title, weight = 0 },
      { widget = input, weight = 0 },
      { widget = hint,  weight = 0 },
    },
  }

  local w, h = opts.width or 400, opts.height or 130
  local px, py = 0, 0
  if self.parent_win then
    px = self.parent_win.x + math.floor((self.parent_win.width  - w) / 2)
    py = self.parent_win.y + math.floor((self.parent_win.height - h) / 2)
  else
    local cx, cy = xcb.query_pointer(self.srv.conn)
    if cx then px = cx - math.floor(w / 2) end
    if cy then py = cy - math.floor(h / 2) end
  end

  local popup
  local closed_by_us = false
  popup = Window.new(self.srv, {
    -- override_redirect: bspwm no lo tila nunca, así el padre
    -- maximizado queda intacto. El WM tampoco le da foco, por eso
    -- hacemos set_input_focus() abajo a mano (sin esto el
    -- TextInput no recibe teclas). parent_window no se pasa: es
    -- solo un hint WM_TRANSIENT_FOR, bspwm lo ignora y forzar
    -- parent hace que shutdown() le devuelva el foco a un padre
    -- que puede estar oculto.
    kind = "menu",
    width = w, height = h,
    x = px, y = py,
    title = opts.title or "Entrada",
    on_draw = function(cr, cw, ch)
      cairo.set_rgb(cr, T.bg_rgb[1], T.bg_rgb[2], T.bg_rgb[3])
      cairo.rectangle(cr, 0, 0, cw, ch)
      cairo.fill(cr)
      cairo.set_rgb(cr, T.accent_rgb[1], T.accent_rgb[2], T.accent_rgb[3])
      cairo.set_line_width(cr, 2)
      cairo.rectangle(cr, 1, 1, cw - 2, ch - 2)
      cairo.stroke(cr)
    end,
    on_key = function(key)
      return input:on_key(key)
    end,
    on_close = function()
      if self.win == popup then
        self.win = nil
        self.input = nil
      end
      if not closed_by_us then
        local cb = opts.on_cancel
        if cb then cb() end
      end
    end,
  })
  popup:set_root(content)
  -- Con override_redirect el WM no le da foco. Lo damos a mano.
  popup:set_input_focus()
  input.window = popup
  input:set_focused(true)
  self.win = popup
end

function Prompt:close()
  if self.win then
    local w = self.win
    self.win = nil
    self.input = nil
    w:close("prompt cerrado")
  end
end

return M
