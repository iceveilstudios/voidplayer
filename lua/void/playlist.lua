local library = require("void.library")
local util = require("void.util")
local M = {}

function M.search(state, query)
    query = util.normalize(query)
    local matches = {}

    for index, path in ipairs(state.tracks) do
        local name = path:gsub("\\", "/"):match("([^/]+)$") or path
        if query == "" or util.normalize(name):find(query, 1, true)
            or util.normalize(path):find(query, 1, true) then
            matches[#matches + 1] = index
        end
    end

    return matches
end

function M.remove(state, index)
    if index < 1 or index > #state.tracks then return false end

    local was_current = index == state.current
    table.remove(state.tracks, index)
    state.player:queue_clear()

    for _, path in ipairs(state.tracks) do
        if not state.player:queue_add(path) then
            state.status = "COULD NOT REBUILD PLAYBACK QUEUE"
            return false
        end
    end

    if #state.tracks == 0 then
        state.current, state.position, state.duration = 0, 0, 0
        state.player:stop()
        state.status = "PLAYLIST EMPTY"
    elseif was_current then
        state.current = math.min(index, #state.tracks)
        library.load(state, state.current, true)
    elseif index < state.current then
        state.current = state.current - 1
        state.player:queue_set_current(state.current - 1)
    elseif state.current > 0 then
        state.player:queue_set_current(state.current - 1)
    end

    return true
end

function M.clear(state)
    state.player:stop()
    state.player:queue_clear()
    state.tracks, state.current = {}, 0
    state.position, state.duration = 0, 0
    state.list_offset = 0
    state.status = "PLAYLIST CLEARED"
end

return M
