local history = require("void.history")
local M = {}
local themes = { "dark-blue", "dark-red", "light-blue", "light-red" }

function M.defaults()
    return { theme_name = "dark-blue", volume = 0.70, shuffle = false, repeat_mode = 0 }
end

function M.normalize(name)
    for _, value in ipairs(themes) do if value == name then return value end end
    return "dark-blue"
end

function M.themes()
    return themes
end

function M.apply(state, saved)
    if type(saved) ~= "table" then return end
    state.theme_name = M.normalize(saved.theme)
    state.shuffle = saved.shuffle == true
    state.repeat_mode = math.max(0, math.min(2, tonumber(saved.repeat_mode) or 0))
end

function M.save(state)
    return history.save_session(state)
end

return M
