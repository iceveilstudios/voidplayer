local util = require("void.util")

local M = {}

function M.new(player)
    return {
        player = player,
        tracks = {},
        current = 0,
        status = "READY WHEN YOU ARE",
        position = 0,
        duration = 0
    }
end

function M.load(state, index, play_now)
    if index < 1 or index > #state.tracks then return false end

    state.current = index
    state.player:queue_set_current(index - 1)

    local ok, message = state.player:load(state.tracks[index])
    if not ok then
        state.status = util.clean(message or "COULD NOT LOAD TRACK")
        return false
    end

    state.position = 0
    state.duration = state.player:duration_ms()
    state.status = "NOW PLAYING"

    if play_now then state.player:play() end
    return true
end

function M.add(state, files)
    local added = 0

    for _, path in ipairs(files) do
        local duplicate = false

        for _, existing in ipairs(state.tracks) do
            if existing == path then
                duplicate = true
                break
            end
        end

        if not duplicate and state.player:queue_add(path) then
            state.tracks[#state.tracks + 1] = path
            added = added + 1
        end
    end

    if added > 0 then
        state.status = tostring(added) .. " TRACK(S) ADDED"
        if state.current == 0 then M.load(state, 1, true) end
    end
end

function M.next(state, ended)
    local index = state.player:queue_next(ended or false)

    if index >= 0 then
        M.load(state, index + 1, true)
    elseif ended then
        state.player:stop()
        state.current = 0
        state.status = "PLAYBACK FINISHED"
    end
end

function M.previous(state)
    if #state.tracks == 0 then return end

    local index = state.player:queue_previous()
    if index >= 0 then M.load(state, index + 1, true) end
end

function M.update(state)
    if state.current > 0 and state.player:is_at_end() then
        M.next(state, true)
    end

    if state.player:state() == 1 then
        state.position = state.player:position_ms()
        state.duration = state.player:duration_ms()
    end
end

return M
