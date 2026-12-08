local media = require("media")

local M = {}
local cache = {}

local function filename(path)
    local normalized = tostring(path):gsub("\\", "/")
    local name = normalized:match("([^/]+)$") or normalized
    return (name:gsub("%.[^%.]+$", ""))
end

local function non_empty(value)
    if type(value) ~= "string" then return nil end
    value = value:gsub("^%s+", ""):gsub("%s+$", "")
    return value ~= "" and value or nil
end

function M.get(path)
    path = tostring(path or "")
    if cache[path] then return cache[path] end

    local base = filename(path)
    local fallback_artist, fallback_title = base:match("^(.-)%s%-%s(.+)$")
    local ok, tags = pcall(media.metadata, path)
    if not ok or type(tags) ~= "table" then tags = {} end

    local title = non_empty(tags.title)
    local artist = non_empty(tags.artist)
    local album = non_empty(tags.album)
    local has_container_tags = title ~= nil or artist ~= nil or album ~= nil

    local result = {
        title = title or fallback_title or base,
        artist = artist or fallback_artist or "",
        album = album or "",
        source = has_container_tags and "ffmpeg" or "filename"
    }

    cache[path] = result
    return result
end

function M.clear(path)
    if path then
        cache[path] = nil
    else
        cache = {}
    end
end

return M
