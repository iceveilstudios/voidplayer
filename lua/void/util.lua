local M = {}

local substitutions = {
    ["á"]="a", ["à"]="a", ["â"]="a", ["ã"]="a", ["ä"]="a",
    ["é"]="e", ["è"]="e", ["ê"]="e", ["ë"]="e",
    ["í"]="i", ["ì"]="i", ["î"]="i", ["ï"]="i",
    ["ó"]="o", ["ò"]="o", ["ô"]="o", ["õ"]="o", ["ö"]="o",
    ["ú"]="u", ["ù"]="u", ["û"]="u", ["ü"]="u",
    ["ç"]="c", ["ñ"]="n",
    ["Á"]="A", ["À"]="A", ["Â"]="A", ["Ã"]="A", ["Ä"]="A",
    ["É"]="E", ["È"]="E", ["Ê"]="E", ["Ë"]="E",
    ["Í"]="I", ["Ì"]="I", ["Î"]="I", ["Ï"]="I",
    ["Ó"]="O", ["Ò"]="O", ["Ô"]="O", ["Õ"]="O", ["Ö"]="O",
    ["Ú"]="U", ["Ù"]="U", ["Û"]="U", ["Ü"]="U",
    ["Ç"]="C", ["Ñ"]="N"
}

function M.clean(value)
    value = tostring(value or "")
    for source, replacement in pairs(substitutions) do
        value = value:gsub(source, replacement)
    end
    return (value:gsub("[^ -~]", "?"))
end

function M.normalize(value)
    value = tostring(value or ""):lower()
    for source, replacement in pairs(substitutions) do
        value = value:gsub(source:lower(), replacement:lower())
    end
    return (value:gsub("%s+", " "))
end

function M.name(path)
    local normalized = tostring(path):gsub("\\", "/")
    return M.clean(normalized:match("([^/]+)$") or normalized)
end

function M.time_text(ms)
    local total = math.max(0, math.floor((ms or 0) / 1000))
    local minutes, seconds = math.floor(total / 60), total % 60

    if minutes >= 60 then
        return string.format("%02d:%02d:%02d",
            math.floor(minutes / 60), minutes % 60, seconds)
    end

    return string.format("%02d:%02d", minutes, seconds)
end

function M.hit(mx, my, x, y, width, height)
    return mx >= x and my >= y and mx <= x + width and my <= y + height
end

function M.rect(ui, x, y, width, height, color)
    ui.rect(x, y, width, height,
        color[1], color[2], color[3], color[4] or 255)
end

function M.text(ui, x, y, value, scale, color)
    ui.text(x, y, M.clean(value), scale or 2,
        color[1], color[2], color[3], color[4] or 255)
end

function M.button(ui, x, y, width, height, label, active, palette, mx, my, clicked)
    local hover = M.hit(mx, my, x, y, width, height)
    local background = active and palette.dark or palette.panel

    if hover then
        background = active and palette.accent or palette.soft
    end

    M.rect(ui, x, y, width, height, background)

    local text_width = #label * 8
    M.text(ui, x + math.max(8, (width - text_width) / 2),
        y + (height - 8) / 2, label, 1, palette.foreground)

    return clicked and hover
end

return M
