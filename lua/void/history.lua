local json = require("void.json")
local M = { max_recent = 50 }

local function quote_path(path)
    return '"' .. tostring(path):gsub('"', '\\"') .. '"'
end

local function data_dir()
    local windows = package.config:sub(1, 1) == "\\"
    local base
    if windows then
        base = os.getenv("APPDATA") or os.getenv("USERPROFILE") or "."
        base = base .. "\\VOID Player"
        os.execute('mkdir ' .. quote_path(base) .. ' 2>nul')
    else
        base = (os.getenv("XDG_DATA_HOME") or ((os.getenv("HOME") or ".") .. "/.local/share"))
            .. "/void-player"
        os.execute('mkdir -p ' .. quote_path(base) .. ' 2>/dev/null')
    end
    return base
end

local function join(name)
    return data_dir() .. (package.config:sub(1, 1) == "\\" and "\\" or "/") .. name
end

local function read(path)
    local file = io.open(path, "rb")
    if not file then return {} end
    local content = file:read("*a")
    file:close()
    local value = json.decode(content)
    return type(value) == "table" and value or {}
end

local function write(path, value)
    local temporary = path .. ".tmp"
    local file = io.open(temporary, "wb")
    if not file then return false end
    local ok, content = pcall(json.encode, value)
    if not ok then file:close(); os.remove(temporary); return false end
    local wrote = file:write(content)
    file:close()
    if not wrote then os.remove(temporary); return false end
    if os.rename(temporary, path) then return true end
    -- Windows may reject replacing an existing file. Move the old file
    -- aside first so a failed replacement can still restore it.
    if package.config:sub(1, 1) == "\\" then
        local backup = path .. ".bak"
        os.remove(backup)
        local had_old = os.rename(path, backup)
        if os.rename(temporary, path) then
            os.remove(backup)
            return true
        end
        if had_old then os.rename(backup, path) end
    end
    os.remove(temporary)
    return false
end

local function available(path)
    if type(path) ~= "string" or path == "" then return false end
    local file = io.open(path, "rb")
    if not file then return false end
    file:close()
    return true
end

local function valid_paths(items)
    local result, seen = {}, {}
    if type(items) ~= "table" then return result end
    for _, path in ipairs(items) do
        if available(path) and not seen[path] then
            seen[path] = true
            result[#result + 1] = path
        end
    end
    return result
end

function M.load_settings()
    return read(join("settings.json"))
end

function M.save_settings(value)
    return write(join("settings.json"), value)
end

function M.load_recent()
    local tracks = valid_paths(read(join("recent_tracks.json")).tracks)
    while #tracks > M.max_recent do table.remove(tracks, 1) end
    return tracks
end

function M.save_recent(paths)
    local tracks = M.load_recent()
    for _, path in ipairs(paths or {}) do
        if available(path) then
            for i = #tracks, 1, -1 do
                if tracks[i] == path then table.remove(tracks, i) end
            end
            tracks[#tracks + 1] = path
        end
    end
    while #tracks > M.max_recent do table.remove(tracks, 1) end
    write(join("recent_tracks.json"), { tracks = tracks })
    return tracks
end

function M.load_session()
    local data = read(join("session.json"))
    local tracks = valid_paths(data.tracks)
    if #tracks == 0 then return nil end
    local index = tonumber(data.current_index) or 1
    if type(data.current_path) == "string" then
        for i, path in ipairs(tracks) do
            if path == data.current_path then index = i break end
        end
    end
    index = math.max(0, math.min(#tracks, math.floor(index)))
    return {
        tracks = tracks,
        current = index,
        shuffle = data.shuffle == true,
        repeat_mode = math.max(0, math.min(2, tonumber(data.repeat_mode) or 0)),
        theme = type(data.theme) == "string" and data.theme or "dark-blue"
    }
end

function M.save_session(state)
    local tracks = valid_paths(state.tracks)
    if #tracks == 0 then M.clear_session(); return true end
    local current_path = state.current > 0 and state.tracks[state.current] or nil
    local current = current_path and 1 or 0
    if current_path then
        for i, path in ipairs(tracks) do
            if path == current_path then current = i break end
        end
    end
    return write(join("session.json"), {
        tracks = tracks,
        current_index = current,
        current_path = current > 0 and tracks[current] or "",
        shuffle = state.shuffle == true,
        repeat_mode = tonumber(state.repeat_mode) or (state.repeat_all and 2 or 0),
        theme = state.theme_name or "dark-blue"
    })
end

function M.clear_session()
    return os.remove(join("session.json"))
end

return M
