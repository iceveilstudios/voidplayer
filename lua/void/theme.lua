local M = {}

local palettes = {
    ["dark-blue"] = { background={12,16,24}, panel={19,26,38}, accent={75,125,224}, dark={35,57,99}, soft={25,39,62}, border={42,52,68}, foreground={231,237,246}, muted={126,140,160} },
    ["dark-red"] = { background={18,8,9}, panel={38,16,20}, accent={200,50,69}, dark={80,31,42}, soft={47,28,37}, border={76,42,49}, foreground={245,231,233}, muted={164,126,132} },
    ["light-blue"] = { background={234,241,248}, panel={215,228,242}, accent={52,120,185}, dark={174,204,229}, soft={198,218,237}, border={184,202,220}, foreground={32,38,49}, muted={91,108,126} },
    ["light-red"] = { background={248,237,237}, panel={240,218,218}, accent={196,59,75}, dark={226,177,183}, soft={238,202,207}, border={222,190,194}, foreground={48,31,34}, muted={125,91,96} }
}

function M.new(name)
    return { name = name or "dark-blue" }
end

function M.colors(theme)
    return palettes[theme.name] or palettes["dark-blue"]
end

function M.toggle(theme)
    local order = {"dark-blue", "dark-red", "light-blue", "light-red"}
    local current = 1
    for i, name in ipairs(order) do if name == theme.name then current = i break end end
    theme.name = order[current % #order + 1]
end

function M.set(theme, name)
    if palettes[name] then theme.name = name end
end

return M
