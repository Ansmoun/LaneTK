-- Prueba del ContextMenu: menú contextual con fade-in, headers,
-- separadores y submenu. Demo determinista: el menú se abre a los
-- 0.8 s y la demo se cierra sola a los 4.5 s.
-- (XTEST es intermitente en sandbox; nada depende de entrada real.)

local Server = require("lib.server")
local Window = require("lib.window")
local theme  = require("lib.theme")
local cairo  = require("lib.cairo")
local anim   = require("lib.anim")
local log    = require("lib.log")
local CM     = require("lib.widgets.contextmenu")

local srv = Server.new { exit_on_empty = true }
anim.init(srv, { fps = 30 })
local T = theme.load()
log.info("contextmenu", "paleta: %s", T.path)

local root_win = Window.new(srv, {
    kind = "normal",
    width = 420, height = 280,
    x = "center", y = "center",
    disable_q_close = true,
    on_draw = function(cr, w, h)
        cairo.set_rgb(cr, 0.10, 0.10, 0.13)
        cairo.paint(cr)
    end,
    on_key = function(key)
        if key.pressed and key.name == "q" then srv:stop() end
        return true
    end,
})

local cm = CM.new(srv, root_win, T)

anim.delay(800, function()
    cm:show(60, 40, {
        { label = "Archivo",  header = true },
        { label = "Abrir",    on_click = function() end },
        { sep = true },
        { label = "Guardar",  on_click = function() end },
        { label = "Abrir con", submenu = {
            { label = "Editor" },
            { label = "Visor" },
        } },
    })
    log.info("contextmenu", "menú demo abierto")
end)

anim.delay(4500, function()
    srv:stop()
end)

srv:run()
