local M = {}
local cache = {}

local function filename(path)
    local normalized = tostring(path):gsub("\\\\", "/")
    local name = normalized:match("([^/]+)$") or normalized
    return (name:gsub("%.[^%.]+$", ""))
end

function M.get(path)
    if cache[path] then return cache[path] end
    local base = filename(path)
    local artist, title = base:match("^(.-)%s%-%s(.+)$")
    local result = {
        title = title or base,
        artist = artist or "",
        album = "",
        source = "filename"
    }
    cache[path] = result
    return result
end

function M.clear(path)
    if path then cache[path] = nil else cache = {} end
end

return M
