local M = {}

function M.clean(value)
    return tostring(value):gsub("[^ -~]", "?")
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

    local text_width = #label * 16
    M.text(ui, x + math.max(8, (width - text_width) / 2),
        y + (height - 16) / 2, label, 2, palette.foreground)

    return clicked and hover
end

return M
