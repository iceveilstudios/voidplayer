local M = {}

local function quote(value)
    value = tostring(value)
    value = value:gsub("\\", "\\\\"):gsub('"', '\\"')
        :gsub("\b", "\\b"):gsub("\f", "\\f")
        :gsub("\n", "\\n"):gsub("\r", "\\r"):gsub("\t", "\\t")
    return '"' .. value .. '"'
end

local function encode(value, stack)
    local kind = type(value)
    if kind == "nil" then return "null" end
    if kind == "boolean" or kind == "number" then return tostring(value) end
    if kind == "string" then return quote(value) end
    if kind ~= "table" then error("unsupported JSON value: " .. kind) end
    if stack[value] then error("circular JSON table") end
    stack[value] = true

    local array, count = true, 0
    for key in pairs(value) do
        count = count + 1
        if type(key) ~= "number" or key < 1 or key % 1 ~= 0 then array = false end
    end
    if array then
        for i = 1, count do if value[i] == nil then array = false break end end
    end

    local parts = {}
    if array then
        for i = 1, count do parts[#parts + 1] = encode(value[i], stack) end
        stack[value] = nil
        return "[" .. table.concat(parts, ",") .. "]"
    end

    for key, item in pairs(value) do
        if type(key) ~= "string" then error("JSON object keys must be strings") end
        parts[#parts + 1] = quote(key) .. ":" .. encode(item, stack)
    end
    stack[value] = nil
    return "{" .. table.concat(parts, ",") .. "}"
end

function M.encode(value)
    return encode(value, {})
end

function M.decode(source)
    if type(source) ~= "string" then return nil, "input is not a string" end
    local pos, length = 1, #source
    local function skip()
        while pos <= length and source:sub(pos, pos):match("%s") do pos = pos + 1 end
    end
    local parse_value
    local function parse_string()
        pos = pos + 1
        local out = {}
        while pos <= length do
            local ch = source:sub(pos, pos)
            if ch == '"' then pos = pos + 1; return table.concat(out) end
            if ch == "\\" then
                pos = pos + 1
                local esc = source:sub(pos, pos)
                local map = {['"']='"', ["\\"]="\\", ["/"]="/", b="\b", f="\f", n="\n", r="\r", t="\t"}
                if map[esc] then out[#out + 1] = map[esc]
                elseif esc == "u" then
                    local hex = source:sub(pos + 1, pos + 4)
                    local code = tonumber(hex, 16)
                    if not code then error("invalid unicode escape") end
                    if code < 128 then out[#out + 1] = string.char(code)
                    elseif code < 2048 then
                        out[#out + 1] = string.char(192 + math.floor(code / 64), 128 + code % 64)
                    else
                        out[#out + 1] = string.char(224 + math.floor(code / 4096),
                            128 + math.floor(code / 64) % 64, 128 + code % 64)
                    end
                    pos = pos + 4
                else error("invalid string escape") end
            else
                out[#out + 1] = ch
            end
            pos = pos + 1
        end
        error("unterminated string")
    end
    parse_value = function()
        skip()
        local ch = source:sub(pos, pos)
        if ch == '"' then return parse_string() end
        if ch == "{" then
            pos = pos + 1
            local object = {}
            skip()
            if source:sub(pos, pos) == "}" then pos = pos + 1; return object end
            while true do
                skip()
                if source:sub(pos, pos) ~= '"' then error("expected object key") end
                local key = parse_string()
                skip()
                if source:sub(pos, pos) ~= ":" then error("expected colon") end
                pos = pos + 1
                object[key] = parse_value()
                skip()
                local sep = source:sub(pos, pos)
                pos = pos + 1
                if sep == "}" then break end
                if sep ~= "," then error("expected comma") end
            end
            return object
        end
        if ch == "[" then
            pos = pos + 1
            local array = {}
            skip()
            if source:sub(pos, pos) == "]" then pos = pos + 1; return array end
            while true do
                array[#array + 1] = parse_value()
                skip()
                local sep = source:sub(pos, pos)
                pos = pos + 1
                if sep == "]" then break end
                if sep ~= "," then error("expected comma") end
            end
            return array
        end
        local tail = source:sub(pos)
        if tail:sub(1, 4) == "true" then pos = pos + 4; return true end
        if tail:sub(1, 5) == "false" then pos = pos + 5; return false end
        if tail:sub(1, 4) == "null" then pos = pos + 4; return nil end
        local number = tail:match("^-?%d+%.?%d*[eE]?[+-]?%d*")
        if number and number ~= "" then pos = pos + #number; return tonumber(number) end
        error("invalid JSON value")
    end
    local ok, result = pcall(parse_value)
    if not ok then return nil, result end
    skip()
    if pos <= length then return nil, "unexpected data after JSON value" end
    return result
end

return M
