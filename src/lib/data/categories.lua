-- data/categories: clasificación de apps por sección freedesktop.
--
-- Lógica pura, sin UI. Mapea Categories= (menu-spec) a un conjunto
-- reducido de secciones visibles. El orden de SECTIONS define el
-- orden del sidebar y de la lista agrupada.
--
-- Uso:
--   local Cat = require("lib.data.categories")
--   local s   = Cat.classify(entry)          -- "juegos", "oficina"...
--   local g   = Cat.group(entries, history)  -- { order={...}, [id]={...} }
--
-- Si una app no matchea ninguna categoría conocida, va a "otros".
-- Si dos categorías apuntan a secciones distintas, gana la primera
-- según el orden de SECTIONS (ver classify).

local M = {}

-- Orden canónico: la primera sección es la más específica, la
-- última es la más genérica. "otros" siempre al final.
--
-- El campo "match" es case-sensitive respecto a los valores que
-- aparecen en Categories= de los .desktop (freedesktop menu-spec).
M.SECTIONS = {
    { id = "recientes", label = "Recientes", icon = "tab-home",  match = {} },
    { id = "todas",     label = "Todas",     icon = "tab-list",  match = {} },

    { id = "lane", label = "LANE", icon = "tab-dashboard",
      match = { "LaneTK" } },

    { id = "desarrollo", label = "Desarrollo", icon = "tab-flask",
      match = { "Development", "IDE", "Debugger", "GUIDesigner",
                "Profiling", "RevisionControl", "Translation",
                "Building", "Database" } },

    { id = "graficos", label = "Gráficos", icon = "tab-foto",
      match = { "Graphics", "2DGraphics", "3DGraphics", "VectorGraphics",
                "RasterGraphics", "Photography", "Scanning", "OCR",
                "Publishing", "Viewer" } },

    { id = "multimedia", label = "Multimedia", icon = "tab-video",
      match = { "AudioVideo", "Audio", "Video", "Player", "Recorder",
                "AudioVideoEditing", "Mixer", "Sequencer", "MIDI",
                "TV", "AudioVideoEditing" } },

    { id = "internet", label = "Internet", icon = "tab-wifi",
      match = { "Network", "Email", "Chat", "IRCClient", "Feed",
                "FileTransfer", "HamRadio", "News", "P2P", "RemoteAccess",
                "Telephony", "VideoConference", "WebBrowser", "InstantMessaging",
                "Dialup", "Email" } },

    { id = "juegos", label = "Juegos", icon = "tab-chip",
      match = { "Game", "ActionGame", "AdventureGame", "ArcadeGame",
                "BoardGame", "BlocksGame", "CardGame", "KidsGame",
                "LogicGame", "RolePlaying", "Shooter", "Simulation",
                "SportsGame", "StrategyGame", "Emulator" } },

    { id = "oficina", label = "Oficina", icon = "tab-book",
      match = { "Office", "WordProcessor", "Spreadsheet", "Presentation",
                "Calendar", "ContactManagement", "Database",
                "Finance", "FlowChart", "PDA", "ProjectManagement",
                "Chart", "TextEditor" } },

    { id = "educacion", label = "Educación", icon = "tab-notes",
      match = { "Education", "Science", "Math", "Astronomy", "Biology",
                "Chemistry", "Geology", "Physics", "Languages",
                "Teaching", "Amusement", "Art", "Construction",
                "Electronics", "Engineering", "Geography", "History",
                "Humanities", "Literature", "MedicalSoftware",
                "Music", "NumericalAnalysis", "ParallelComputing",
                "Robotics", "Spirituality", "Sports" } },

    { id = "sistema", label = "Sistema", icon = "tab-settings",
      match = { "System", "Settings", "DesktopSettings", "HardwareSettings",
                "PackageManager", "Security", "FileTools", "FileManager",
                "TerminalEmulator", "Filesystem", "Monitor", "Printing",
                "Emulator", "Accessibility", "Core", "Screensaver",
                "X-System" } },

    { id = "utilidades", label = "Utilidades", icon = "tab-tree",
      match = { "Utility", "Accessories", "Archiving", "Compression",
                "Calculator", "Clock", "TextTools", "FileTools",
                "ConsoleOnly", "FileManager", "X-Utility" } },

    { id = "otros", label = "Otros", icon = "tab-eye",
      match = {} },
}

-- Índice id -> sección, para lookups O(1).
local BY_ID = {}
for i, s in ipairs(M.SECTIONS) do
    s.order = i
    BY_ID[s.id] = s
end

-- Índice categoría_freedesktop -> id_de_sección. Se construye una
-- sola vez invirtiendo los match de cada sección.
local CAT_TO_SECTION = {}
for _, s in ipairs(M.SECTIONS) do
    for _, cat in ipairs(s.match) do
        if not CAT_TO_SECTION[cat] then
            CAT_TO_SECTION[cat] = s.id
        end
    end
end

function M.get(id)
    return BY_ID[id]
end

function M.ids()
    local out = {}
    for i, s in ipairs(M.SECTIONS) do out[i] = s.id end
    return out
end

-- Devuelve el id de la sección principal de una entry. Camina las
-- categories en orden y devuelve la primera que matchee. Si no hay
-- match, "otros".
function M.classify(entry)
    if not entry or type(entry.categories) ~= "table" then
        return "otros"
    end
    -- Ordenar las categorías de la app por el orden de sección
    -- para que "Game;Utility;" caiga en juegos, no en utilidades.
    local best_id, best_ord = nil, nil
    for _, cat in ipairs(entry.categories) do
        local sid = CAT_TO_SECTION[cat]
        if sid then
            local s = BY_ID[sid]
            if not best_ord or s.order < best_ord then
                best_id, best_ord = sid, s.order
            end
        end
    end
    return best_id or "otros"
end

-- Agrupa una lista de entries por sección. Devuelve:
--   { order = {"recientes","todas","desarrollo",...},
--     ["recientes"] = { entries... },
--     ["desarrollo"] = { entries... },
--     ... }
-- Solo incluye secciones con al menos un entry en order, EXCEPTO
-- "recientes" y "todas" que siempre están (aunque vacías).
--
-- history: opcional, lista de entries ordenadas por frecuencia
-- (ver data/launcher.history_top). Si está presente, la sección
-- "recientes" se llena con ella.
function M.group(entries, history)
    local g = { order = {} }
    for _, s in ipairs(M.SECTIONS) do
        g[s.id] = {}
    end

    if history then
        for _, e in ipairs(history) do
            g["recientes"][#g["recientes"] + 1] = e
        end
    end

    for _, e in ipairs(entries or {}) do
        local sid = M.classify(e)
        g[sid][#g[sid] + 1] = e
    end

    -- "todas" = todas las entries, en el orden original.
    for _, e in ipairs(entries or {}) do
        g["todas"][#g["todas"] + 1] = e
    end

    -- Orden de aparición: siempre las mismas dos primeras, después
    -- solo las secciones con contenido.
    if #g["recientes"] > 0 then g.order[#g.order + 1] = "recientes" end
    if #g["todas"]     > 0 then g.order[#g.order + 1] = "todas"     end
    for _, s in ipairs(M.SECTIONS) do
        if s.id ~= "recientes" and s.id ~= "todas" then
            if #g[s.id] > 0 then
                g.order[#g.order + 1] = s.id
            end
        end
    end

    return g
end

return M
