local M = {}

function M.confirm_clear(state)
    -- A real modal requires a native SDL dialog binding. Keep the action
    -- explicit and callable by a future confirmation UI.
    return #state.tracks > 0
end

function M.message(state, message)
    state.status = tostring(message or "")
end

return M
