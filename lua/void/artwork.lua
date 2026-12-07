local M = {}
local cache = {}

-- The current SDL3 Lua binding has no image/texture API yet.
-- Keep this interface ready for the native decoder without pretending
-- that embedded covers can already be rendered.
function M.get(path)
    if cache[path] then return cache[path] end
    local result = { available = false, color = nil, texture = nil }
    cache[path] = result
    return result
end

function M.clear(path)
    if path then cache[path] = nil else cache = {} end
end

return M
