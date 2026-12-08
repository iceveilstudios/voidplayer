local M = {}

function M.draw(ui, path, x, y, width, height)
    if type(path) ~= "string" or path == "" then return false end
    return ui.draw_cover(path, x, y, width, height)
end

return M
