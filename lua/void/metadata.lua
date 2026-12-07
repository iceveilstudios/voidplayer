local ui = require("ui")
local M = {}
local cache = {}
local MAX_TAG_BYTES = 16 * 1024 * 1024
local MAX_OGG_SCAN = 1024 * 1024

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

local function syncsafe(data, offset)
    local a, b, c, d = data:byte(offset, offset + 3)
    if not a or not b or not c or not d or a > 127 or b > 127 or c > 127 or d > 127 then
        return nil
    end
    return a * 2097152 + b * 16384 + c * 128 + d
end

local function decode_text(data)
    if #data == 0 then return "" end
    local encoding = data:byte(1)
    data = data:sub(2)

    if encoding == 3 then
        return data:match("^[^\0]*") or ""
    end

    if encoding == 0 then
        local output = {}
        for i = 1, #data do
            local byte = data:byte(i)
            if byte == 0 then break end
            output[#output + 1] = utf8.char(byte)
        end
        return table.concat(output)
    end

    if encoding ~= 1 and encoding ~= 2 then return "" end

    local little = encoding == 1
    local offset = 1
    if encoding == 1 and #data >= 2 then
        local a, b = data:byte(1, 2)
        if a == 0xFE and b == 0xFF then
            little, offset = false, 3
        elseif a == 0xFF and b == 0xFE then
            little, offset = true, 3
        end
    end

    local output = {}
    while offset + 1 <= #data do
        local a, b = data:byte(offset, offset + 1)
        local code = little and (a + b * 256) or (a * 256 + b)
        offset = offset + 2
        if code == 0 then break end

        if code >= 0xD800 and code <= 0xDBFF and offset + 1 <= #data then
            local c, d = data:byte(offset, offset + 1)
            local low = little and (c + d * 256) or (c * 256 + d)
            if low >= 0xDC00 and low <= 0xDFFF then
                code = 0x10000 + (code - 0xD800) * 1024 + (low - 0xDC00)
                offset = offset + 2
            end
        end

        if code < 0xD800 or code > 0xDFFF then
            output[#output + 1] = utf8.char(code)
        end
    end
    return table.concat(output)
end

local function assign(tags, key, value, source)
    value = non_empty(value)
    if not value then return end

    key = key:upper()
    local recognized = false
    if (key == "TIT2" or key == "TT2" or key == "TITLE") and not tags.title then
        tags.title = value
        recognized = true
    elseif (key == "TPE1" or key == "TP1" or key == "ARTIST") and not tags.artist then
        tags.artist = value
        recognized = true
    elseif (key == "TALB" or key == "TAL" or key == "ALBUM") and not tags.album then
        tags.album = value
        recognized = true
    end
    if recognized then tags.source = tags.source or source end
end

local function parse_id3(path)
    local header = ui.read_file_range(path, 0, 10)
    if type(header) ~= "string" or #header ~= 10 or header:sub(1, 3) ~= "ID3" then
        return nil
    end

    local version = header:byte(4)
    if version < 2 or version > 4 then return nil end

    local size = syncsafe(header, 7)
    if not size or size <= 0 or size > MAX_TAG_BYTES then return nil end

    local body = ui.read_file_range(path, 10, size)
    if type(body) ~= "string" or #body ~= size then return nil end

    local tags = {}
    local offset = 1
    local flags = header:byte(6) or 0

    if (flags & 0x40) ~= 0 and #body >= 4 then
        if version == 3 then
            local extended = string.unpack(">I4", body)
            offset = math.min(#body + 1, 5 + extended)
        elseif version == 4 then
            local extended = syncsafe(body, 1)
            if extended then offset = math.min(#body + 1, 1 + extended) end
        end
    end

    local id_size = version == 2 and 3 or 4
    local frame_header = version == 2 and 6 or 10

    while offset + frame_header - 1 <= #body do
        local id = body:sub(offset, offset + id_size - 1)
        if id:find("^\0") or id == "" then break end

        local frame_size
        if version == 2 then
            local a, b, c = body:byte(offset + 3, offset + 5)
            frame_size = a * 65536 + b * 256 + c
        elseif version == 4 then
            frame_size = syncsafe(body, offset + 4)
        else
            frame_size = string.unpack(">I4", body, offset + 4)
        end

        if not frame_size or frame_size <= 0 then break end
        local data_start = offset + frame_header
        local data_end = data_start + frame_size - 1
        if data_end > #body then break end

        if id == "TIT2" or id == "TPE1" or id == "TALB" or
           id == "TT2" or id == "TP1" or id == "TAL" then
            assign(tags, id, decode_text(body:sub(data_start, data_end)), "id3v2")
        end

        offset = data_end + 1
        if tags.title and tags.artist and tags.album then break end
    end

    return next(tags) and tags or nil
end

local function read_le32(data, offset)
    if offset + 3 > #data then return nil end
    local a, b, c, d = data:byte(offset, offset + 3)
    return a + b * 256 + c * 65536 + d * 16777216
end

local function parse_vorbis_comments(data, offset)
    local vendor_size = read_le32(data, offset)
    if not vendor_size then return nil end
    offset = offset + 4 + vendor_size

    local count = read_le32(data, offset)
    if not count or count > 100000 then return nil end
    offset = offset + 4

    local tags = {}
    for _ = 1, count do
        local entry_size = read_le32(data, offset)
        if not entry_size then return nil end
        offset = offset + 4
        if entry_size > #data - offset + 1 then return nil end

        local entry = data:sub(offset, offset + entry_size - 1)
        offset = offset + entry_size
        local key, value = entry:match("^([^=]+)=(.*)$")
        if key then assign(tags, key, value, "vorbis") end
    end
    return next(tags) and tags or nil
end

local function parse_flac(path)
    if ui.read_file_range(path, 0, 4) ~= "fLaC" then return nil end

    local offset, is_last, scanned = 4, false, 0
    while not is_last and scanned < MAX_TAG_BYTES do
        local block = ui.read_file_range(path, offset, 4)
        if type(block) ~= "string" or #block ~= 4 then break end

        local first, a, b, c = block:byte(1, 4)
        is_last = (first & 0x80) ~= 0
        local kind = first & 0x7F
        local size = a * 65536 + b * 256 + c
        if size > MAX_TAG_BYTES or scanned + size > MAX_TAG_BYTES then break end

        if kind == 4 then
            local contents = ui.read_file_range(path, offset + 4, size)
            if type(contents) == "string" and #contents == size then
                local tags = parse_vorbis_comments(contents, 1)
                if tags then return tags end
            end
        end

        offset = offset + 4 + size
        scanned = scanned + size + 4
    end
    return nil
end

local function parse_ogg(path)
    local data = ui.read_file_range(path, 0, MAX_OGG_SCAN)
    if type(data) ~= "string" then return nil end

    local marker = data:find("OpusTags", 1, true)
    local marker_size = 8
    if not marker then
        marker = data:find(string.char(3) .. "vorbis", 1, true)
        marker_size = 7
    end
    if not marker then return nil end
    return parse_vorbis_comments(data, marker + marker_size)
end

local function read_tags(path)
    local parsers = { parse_id3, parse_flac, parse_ogg }
    for _, parser in ipairs(parsers) do
        local ok, tags = pcall(parser, path)
        if ok and type(tags) == "table" then return tags end
    end
    return nil
end

function M.get(path)
    if cache[path] then return cache[path] end

    local base = filename(path)
    local artist, title = base:match("^(.-)%s%-%s(.+)$")
    local tags = read_tags(path) or {}

    local data = {
        title = non_empty(tags.title) or title or base,
        artist = non_empty(tags.artist) or artist or "",
        album = non_empty(tags.album) or "",
        source = tags.source or "filename"
    }

    cache[path] = data
    return data
end

function M.clear(path)
    if path then cache[path] = nil else cache = {} end
end

return M
