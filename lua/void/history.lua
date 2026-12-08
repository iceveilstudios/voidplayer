local json = require("void.json")
local ui = require("ui")

local M = { max_recent = 50 }
local cached_data_dir

local function data_dir()
    if cached_data_dir then return cached_data_dir end

    local windows = package.config:sub(1, 1) == "\\"
    local base

    if windows then
        base = os.getenv("APPDATA") or os.getenv("USERPROFILE") or "."
        base = base .. "\\Iceveil Studios\\VOID Player"
    else
        base = os.getenv("XDG_DATA_HOME")
            or ((os.getenv("HOME") or ".") .. "/.local/share")
        base = base .. "/Iceveil Studios/VOID Player"
    end

    local ok = ui.ensure_dir(base)
    if not ok then return nil end

    cached_data_dir = base
    return cached_data_dir
end

local function join(name)
    local base = data_dir()
    if not base then return nil end
    return base .. (package.config:sub(1, 1) == "\\" and "\\" or "/") .. name
end

local function read(path)
    if not path then return {} end
    local content = ui.read_file(path)
    if type(content) ~= "string" then return {} end

    local value = json.decode(content)
    return type(value) == "table" and value or {}
end

local function write(path, value)
    if not path then return false end

    local ok, content = pcall(json.encode, value)
    if not ok then return false end

    local temporary = path .. ".tmp"
    if not ui.write_file(temporary, content) then
        ui.remove_file(temporary)
        return false
    end

    if ui.rename_file(temporary, path) then
        return true
    end

    -- Windows does not replace an existing destination with rename().
    if package.config:sub(1, 1) == "\\" then
        local backup = path .. ".bak"
        ui.remove_file(backup)
        local had_old = ui.rename_file(path, backup)
        if ui.rename_file(temporary, path) then
            ui.remove_file(backup)
            return true
        end
        if had_old then ui.rename_file(backup, path) end
    end

    ui.remove_file(temporary)
    return false
end

local function available(path)
    return type(path) == "string" and path ~= "" and ui.file_exists(path)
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

    local index = tonumber(data.current_index) or 0
    if type(data.current_path) == "string" and data.current_path ~= "" then
        for i, path in ipairs(tracks) do
            if path == data.current_path then
                index = i - 1
                break
            end
        end
    end

    index = math.max(0, math.min(#tracks - 1, math.floor(index)))
    return {
        tracks = tracks,
        current = index + 1,
        shuffle = data.shuffle == true,
        repeat_mode = math.max(0, math.min(2, tonumber(data.repeat_mode) or (data["repeat"] == true and 1 or 0))),
        theme = type(data.theme) == "string" and data.theme or "dark-blue"
    }
end

function M.save_session(state)
    local tracks = valid_paths(state.tracks)
    if #tracks == 0 then
        M.clear_session()
        return true
    end

    local current_path = state.current > 0 and state.tracks[state.current] or nil
    local current_index = 0

    if current_path then
        for i, path in ipairs(tracks) do
            if path == current_path then
                current_index = i - 1
                break
            end
        end
    end

    local repeat_mode = tonumber(state.repeat_mode) or 0
    repeat_mode = math.max(0, math.min(2, repeat_mode))

    return write(join("session.json"), {
        schema_version = 2,
        tracks = tracks,
        current_index = current_index,
        current_path = current_path or "",
        shuffle = state.shuffle == true,
        ["repeat"] = repeat_mode ~= 0,
        repeat_mode = repeat_mode,
        theme = state.theme_name or "dark-blue"
    })
end

function M.clear_session()
    local path = join("session.json")
    if not path then return false end
    return ui.remove_file(path)
end

return M
