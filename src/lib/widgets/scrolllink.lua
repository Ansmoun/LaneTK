-- Coordina un ScrollView con un ScrollBar. Cablea el flujo
-- bidireccional sin bucles:
--   list:on_change -> sb:set_offset(silent) + sb:set_offset_max
--   sb:on_change   -> list:set_offset
--
-- Version horizontal (link_horizontal): usa offset_x del list y
-- el ScrollBar con orientation=horizontal.

local M = {}

function M.link(list, sb)
    list:on_change(function(off, max)
        sb:set_offset(off, true)
        sb:set_offset_max(max)
    end)
    sb:on_change(function(new_off)
        list:set_offset(new_off)
    end)
end

function M.link_horizontal(list, sb)
    list:on_change(function(_off, _max, ox, ox_max)
        sb:set_offset(ox or 0, true)
        sb:set_offset_max(ox_max or 0)
    end)
    sb:on_change(function(new_off)
        list:set_offset_x(new_off)
    end)
end

return M
