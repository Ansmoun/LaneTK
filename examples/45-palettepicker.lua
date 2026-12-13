-- Prueba del PalettePicker: lista de paletas con swatches, selección
-- por clic. Demo determinista: muestra las paletas del catálogo y se
-- cierra sola a los 4.5 s. (XTEST es intermitente en sandbox; nada
-- depende de entrada real.)

local Server = require("lib.server")
local Window = require("lib.window")
local theme  = require("lib.theme")
local cairo  = require("lib.cairo")
local anim   = require("lib.anim")
local log    = require("lib.log")
local W      = require("lib.widgets")

local srv = Server.new { exit_on_empty = true }
anim.init(srv, { fps = 30 })
local T = theme.load()
log.info("palettepicker", "paleta: %s", T.path)

local names = theme.list_palettes()
log.info("palettepicker", "%d paletas en el catálogo", #names)

local picked = nil
local picker = W.PalettePicker.new {
    dir = theme.PALETTE_DIR,
    names = names,
    selected = (T.path:match("([^/]+)%.lua$")),
    theme = T,
    on_select = function(name)
        picked = name
        log.info("palettepicker", "seleccionada: %s", name)
    end,
}

Window.new(srv, {
    kind = "normal",
    width = 320, height = 300,
    x = "center", y = "center",
    disable_q_close = true,
    on_draw = function(cr, w, h)
        cairo.set_rgb(cr, T.bg_rgb[1], T.bg_rgb[2], T.bg_rgb[3])
        cairo.paint(cr)
        picker:layout(20, 20, w - 20, h - 20)
        picker:draw(cr)
    end,
    on_mouse = function(mx, my, button)
        if button == 1 then
            picker:on_mouse_press(mx - 20, my - 20, button)
        end
    end,
    on_key = function(key)
        if key.pressed and key.name == "q" then srv:stop() end
        return true
    end,
})

anim.delay(4500, function()
    log.info("palettepicker", "fin demo (picked=%s)",
        picked or "ninguna")
    srv:stop()
end)

srv:run()
