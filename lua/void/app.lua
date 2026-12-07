local audio = require("void")
local ui = require("ui")
local library = require("void.library")
local screen = require("void.screen")
local theme_module = require("void.theme")
local history = require("void.history")
local settings = require("void.settings")

local M = {}

local function restore_tracks(player, state, tracks, current)
    state.tracks = tracks
    state.current = current or 0

    for _, path in ipairs(state.tracks) do
        if not player:queue_add(path) then
            error("could not restore a track into the native queue: " .. tostring(path))
        end
    end

    if state.current > 0 then
        library.load(state, state.current, true)
    end
end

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

    local state
    local ok, failure = xpcall(function()
        state = library.new(player)
        state.volume = 0.70
        state.search = ""
        state.search_active = false
        state.list_offset = 0
        state.sidebar_visible = true
        state.theme_name = "dark-blue"

        local saved = history.load_session()
        settings.apply(state, settings.load())

        if saved then
            if ui.confirm(
                "VOID PLAYER",
                "Found a previous session with " .. #saved.tracks
                    .. " track(s). Restore the playlist?"
            ) then
                settings.apply(state, saved)
                restore_tracks(player, state, saved.tracks, saved.current)
                state.status = "SESSION RESTORED"
            else
                history.clear_session()
                state.status = "NEW SESSION"
            end
        else
            local recent = history.load_recent()
            if #recent > 0 and ui.confirm(
                "VOID PLAYER",
                "Found " .. #recent .. " recent track(s). Add them to the playlist?"
            ) then
                library.add(state, recent)
                if state.current == 0 and #state.tracks > 0 then
                    library.load(state, 1, true)
                end
            end
        end

        local theme = theme_module.new(state.theme_name or "dark-blue")
        player:set_volume(state.volume)
        player:set_shuffle(state.shuffle)

        while ui.poll() do
            local mx, my, clicked = ui.mouse()
            local width, height = ui.size()
            local files = ui.take_files()

            if #files > 0 then
                ui.set_text_input_active(false)
                state.search_active = false
                library.add(state, files)
            end

            state.theme_name = theme.name
            library.update(state)
            screen.draw(ui, state, theme, mx, my, clicked, width, height)
            ui.delay(12)
        end

        state.theme_name = theme.name
    end, debug.traceback)

    if state then
        pcall(settings.save, state)
    end
    pcall(function() player:stop() end)
    pcall(ui.close)

    if not ok then
        error(failure, 0)
    end

    return 0
end

return M
