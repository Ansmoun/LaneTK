-- spec_textarea.lua: specs del widget TextArea (construcción y texto,
-- sin X: el draw se prueba en el E2E del editor).
-- Uso: ./run tests/spec_textarea.lua
local TextArea = require("lib.widgets.textarea")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)"):format(tostring(b), tostring(a), ctx or "")) end
end

local function new(text)
    return TextArea.new { text = text or "", focused = true }
end

spec("set_text: divide en líneas, incluye vacías", function()
    local ta = new("hola\n\nmundo")
    eq(#ta.lines, 3)
    eq(ta.lines[2], "")
    eq(ta:get_text(), "hola\n\nmundo")
end)

spec("insert y backspace UTF-8", function()
    local ta = new("ab")
    ta.cur_c = 3
    ta:insert_char("ñ")          -- 2 bytes
    eq(ta:get_text(), "abñ")
    eq(ta.cur_c, 5)
    ta:backspace()
    eq(ta:get_text(), "ab")
    eq(ta.cur_c, 3)
end)

spec("backspace al inicio une con la línea anterior", function()
    local ta = new("uno\ndos")
    ta.cur_l = 2; ta.cur_c = 1
    ta:backspace()
    eq(ta:get_text(), "unodos")
    eq(ta.cur_l, 1)
    eq(ta.cur_c, 4)
end)

spec("delete al final une la línea siguiente", function()
    local ta = new("uno\ndos")
    ta.cur_l = 1; ta.cur_c = 4
    ta:delete()
    eq(ta:get_text(), "unodos")
end)

spec("newline parte la línea y hereda el resto", function()
    local ta = new("abcd")
    ta.cur_c = 3
    ta:newline()
    eq(ta:get_text(), "ab\ncd")
    eq(ta.cur_l, 2); eq(ta.cur_c, 1)
end)

spec("movimiento con memoria de columna", function()
    local ta = new("abcdef\nxy")
    ta.cur_l = 1; ta.cur_c = 5
    ta:move_down()
    eq(ta.cur_l, 2); eq(ta.cur_c, 3)  -- clamp a len+1 = 3
    ta:move_up()
    eq(ta.cur_l, 1); eq(ta.cur_c, 5)  -- recuerda col 5
end)

spec("home/end de línea", function()
    local ta = new("hola")
    ta.cur_c = 3
    ta:move_home(); eq(ta.cur_c, 1)
    ta:move_end();  eq(ta.cur_c, 5)
end)

spec("search_next: encuentra, avanza y hace wrap", function()
    local ta = new("uno dos\n tres uno")
    local ok = ta:search_next("uno")
    eq(ok, true); eq(ta.cur_l, 1)
    ok = ta:search_next("uno")
    eq(ok, true); eq(ta.cur_l, 2); eq(ta.cur_c, 7)
    ok = ta:search_next("uno")
    eq(ok, true); eq(ta.cur_l, 1)     -- wrap
end)

spec("search_next: sin match devuelve false sin mover", function()
    local ta = new("abc")
    local ok = ta:search_next("zzz")
    eq(ok, false)
    eq(ta.cur_l, 1); eq(ta.cur_c, 1)
end)

spec("on_key: texto imprimible y teclas de control", function()
    local ta = new("")
    ta:on_key({ pressed = true, text = "h" })
    ta:on_key({ pressed = true, text = "i" })
    eq(ta:get_text(), "hi")
    ta:on_key({ pressed = true, name = "BackSpace" })
    eq(ta:get_text(), "h")
    ta:on_key({ pressed = true, name = "Return" })
    ta:on_key({ pressed = true, name = "Return" })
    eq(#ta.lines, 3)
end)

spec("scroll: cursor al final visible hace scroll", function()
    local ta = new("")
    for i = 1, 20 do ta:newline() end
    eq(#ta.lines, 21)
    eq(ta.cur_l, 21)
    eq(ta.top_line, 21 - ta.visible_lines + 1)
end)

spec("on_change notifica en edición, no en movimiento", function()
    local fired = 0
    local ta = new("abc")
    ta.on_change = function() fired = fired + 1 end
    ta:move_left(); ta:move_right()
    eq(fired, 0)
    ta:insert_char("x")
    eq(fired, 1)
end)

print(("spec_textarea: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
