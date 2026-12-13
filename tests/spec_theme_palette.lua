-- spec_theme_palette.lua — resolución de la paleta activa (B6).
-- Uso: ./run tests/spec_theme_palette.lua
-- El env del proceso fija un caso; los demás se prueban lanzando
-- hijos con su propio entorno (el módulo cachea por env al cargar).

local function run_case(env_pairs)
    local envs = {}
    for _, kv in ipairs(env_pairs) do
        envs[#envs + 1] = kv[1] .. "=" .. kv[2]
    end
    local p = io.popen(table.concat(envs, " ")
        .. " ./run -e '"
        .. 'local t = require("lib.theme"); io.write(t.find_palette_path())'
        .. "' 2>/dev/null")
    local out = p:read("*a") or ""
    p:close()
    return out
end

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end

spec("config.lua theme.palette resuelve la paleta nombrada", function()
    local out = run_case({
        { "LANE_DESKTOP_CONFIG", "/tmp/spec-theme-nord.lua" },
        { "LANETK_PALETTE", "" },
    })
    assert(out:match("nord%.lua$"), "esperado nord.lua, obtenido: " .. out)
end)

spec("typo en theme.palette cae al default (gruvbox-warm)", function()
    local out = run_case({
        { "LANE_DESKTOP_CONFIG", "/tmp/spec-theme-bad.lua" },
        { "LANETK_PALETTE", "" },
    })
    assert(out:match("gruvbox%-warm%.lua$"), "esperado default, obtenido: " .. out)
end)

spec("LANETK_PALETTE tiene prioridad sobre config.lua", function()
    local out = run_case({
        { "LANE_DESKTOP_CONFIG", "/tmp/spec-theme-nord.lua" },
        { "LANETK_PALETTE", "dracula" },
    })
    assert(out:match("dracula%.lua$"), "esperado dracula.lua, obtenido: " .. out)
end)

print(("spec_theme_palette: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
