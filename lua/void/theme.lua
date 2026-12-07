local M = {}

function M.new()
    return { red = false }
end

function M.colors(theme)
    if theme.red then
        return {
            accent = {210, 65, 78},
            dark = {80, 31, 42},
            soft = {47, 28, 37}
        }
    end

    return {
        accent = {75, 125, 224},
        dark = {35, 57, 99},
        soft = {25, 39, 62}
    }
end

function M.toggle(theme)
    theme.red = not theme.red
end

return M
