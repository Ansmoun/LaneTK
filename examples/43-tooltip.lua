-- Prueba del Tooltip: burbuja flotante con fade-in, anclada a un
-- widget (hover) o manual cerca del cursor con timeout.
--
-- Hover real no es inyectable de forma determinista en sandbox
-- (XTEST intermitente), asi que la demo manual se dispara con un
-- delay de anim a los 1.5 s y se autocierra a los 3 s: capturable.

local Server = require("lib.server")
local Window = require("lib.window")
local theme  = require("lib.theme")
local W      = require("lib.widgets")
local cairo  = require("lib.cairo")
local anim   = require("lib.anim")
local log    = require("lib.log")
local Tooltip = require("lib.widgets.tooltip")

local srv = Server.new { exit_on_empty = true }
anim.init(srv, { fps = 30 })
local T = theme.load()
log.info("tooltip", "paleta: %s", T.path)

local hint = W.Text.new {
    text = "Pasa el cursor por el boton; la demo manual sale sola",
    font = "DejaVu Sans 12",
    align = "center",
    r = 0.85, g = 0.85, b = 0.9,
}

local demo_btn = W.Button.new {
    text = "Guardame",
    on_click = function() end,
}

Tooltip.attach(srv, demo_btn, T, {
    text = "Guarda el documento (Ctrl+S)",
    delay_ms = 300,
})

local root = W.Group.new {
    orientation = "vertical",
    spacing = 20,
    padding = 30,
    children = { { widget = demo_btn, weight = 0 }, { widget = hint, weight = 0 } },
}

Window.new(srv, {
    kind = "normal",
    width = 480, height = 220,
    x = "center", y = "center",
    disable_q_close = true,
    on_draw = function(cr, w, h)
        cairo.set_rgb(cr, 0.10, 0.10, 0.13)
        cairo.paint(cr)
    end,
    on_key = function(key)
        if key.pressed and key.name == "q" then srv:quit() end
        return true
    end,
}):set_root(root)

-- Demo determinista: tooltip manual junto al cursor, con timeout.
anim.delay(1500, function()
    local tip = Tooltip.show(srv, T, {
        text = "Tooltip manual\nsegunda linea",
        timeout_ms = 3000,
    })
    log.info("tooltip", "demo mostrada (timeout 3 s)")
    return tip
end)

srv:run()
