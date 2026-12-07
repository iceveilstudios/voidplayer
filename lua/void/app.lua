local audio = require("void")
local ui = require("ui")
local library = require("void.library")
local screen = require("void.screen")
local theme_module = require("void.theme")
local history = require("void.history")
local settings = require("void.settings")

local M = {}

function M.run()
    local opened, open_error = ui.open("VOID PLAYER", 1040, 720)
    if not opened then error("could not open VOID PLAYER: " .. tostring(open_error)) end

    local player, player_error = audio.create_player()
    if not player then
        ui.close()
        error("could not initialize audio: " .. tostring(player_error))
    end

    local state = library.new(player)
    state.volume = 0.70
    local saved = history.load_session()
    settings.apply(state, settings.load())
    if saved then settings.apply(state, saved) end
    local theme = theme_module.new(state.theme_name or "dark-blue")
    player:set_volume(state.volume)
    player:set_shuffle(state.shuffle)

    if saved then
        state.tracks = saved.tracks
        state.current = saved.current
        state.shuffle = saved.shuffle
        state.repeat_mode = saved.repeat_mode
        for _, path in ipairs(state.tracks) do player:queue_add(path) end
        player:set_shuffle(state.shuffle)
        player:set_volume(state.volume)
        if state.current > 0 then library.load(state, state.current, false) end
        state.status = "SESSION RESTORED"
    end

    while ui.poll() do
        local mx, my, clicked = ui.mouse()
        local width, height = ui.size()
        local files = ui.take_files()
        if #files > 0 then library.add(state, files) end

        state.theme_name = theme.name
        library.update(state)
        screen.draw(ui, state, theme, mx, my, clicked, width, height)
        ui.delay(12)
    end

    state.theme_name = theme.name
    history.save_session(state)
    settings.save(state)
    player:stop()
    ui.close()
end

return M
