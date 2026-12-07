local audio = require("void")
local ui = require("ui")
local library = require("void.library")
local screen = require("void.screen")
local theme_module = require("void.theme")

local M = {}

function M.run()
    local opened, open_error = ui.open("VOID PLAYER", 1040, 720)
    if not opened then
        error("could not open VOID PLAYER: " .. tostring(open_error))
    end

    local player, player_error = audio.create_player()
    if not player then
        ui.close()
        error("could not initialize audio: " .. tostring(player_error))
    end

    local state = library.new(player)
    state.volume = 0.70
    state.shuffle = false
    state.repeat_all = false
    player:set_volume(state.volume)

    local theme = theme_module.new()

    while ui.poll() do
        local mx, my, clicked = ui.mouse()
        local width, height = ui.size()
        local files = ui.take_files()

        if #files > 0 then library.add(state, files) end

        library.update(state)
        screen.draw(ui, state, theme, mx, my, clicked, width, height)
        ui.delay(12)
    end

    player:stop()
    ui.close()
end

return M
