local util = require("void.util")
local playlist = require("void.playlist")
local library = require("void.library")
local theme_module = require("void.theme")
local artwork = require("void.artwork")

local M = {}

function M.draw(ui, state, theme, mx, my, clicked, width, height)
    local palette = theme_module.colors(theme)
    local muted, white = palette.muted, palette.foreground
    local tracks = state.tracks
    local current = state.current
    local player = state.player
    local volume = state.volume or 0.70
    local sidebar_visible = state.sidebar_visible ~= false
    local sx, sw = 24, 310
    local cx = sidebar_visible and 358 or 24
    local cw = math.max(350, width - (sidebar_visible and 386 or 48))
    local mouse_down = ui.mouse_down()

    local rect = function(x, y, w, h, color)
        util.rect(ui, x, y, w, h, color)
    end
    local text = function(x, y, value, scale, color)
        util.text(ui, x, y, value, scale, color)
    end
    local button = function(x, y, w, h, label, active)
        return util.button(ui, x, y, w, h, label, active,
            palette, mx, my, clicked)
    end

    state.search = state.search or ""
    state.list_offset = state.list_offset or 0

    if state.search_active then
        state.search = ui.get_text_input()
        if not ui.text_input_active() then
            state.search_active = false
        end
    end

    ui.begin_frame(table.unpack(palette.background))

    text(26, 24, "VOID PLAYER", 3, white)
    text(28, 58, "ICEVEIL STUDIOS / NATIVE AUDIO", 1, muted)
    rect(24, 82, width - 48, 1, palette.border)

    local sidebar_clicked = button(width - 300, 25, 112, 38,
        sidebar_visible and "HIDE LIST" or "SHOW LIST", false)
    local theme_clicked = button(width - 172, 25, 142, 38,
        theme.name:upper():gsub("%-", " "), false)

    local add_clicked, remove_clicked, clear_clicked = false, false, false

    if sidebar_visible then
    -- Library and search
    rect(sx, 104, sw, height - 146, palette.panel)
    text(42, 124, "YOUR LIBRARY", 2, white)
    local count_label = #tracks == 1 and "1 TRACK" or tostring(#tracks) .. " TRACKS"
    text(42, 151, count_label, 1, muted)
    rect(42, 174, sw - 36, 1, palette.border)

    local search_x, search_y, search_w, search_h = 42, 185, sw - 36, 32
    local search_hover = util.hit(mx, my, search_x, search_y, search_w, search_h)
    rect(search_x, search_y, search_w, search_h,
        (state.search_active or search_hover) and palette.soft or palette.background)
    text(search_x + 9, search_y + 10,
        state.search == "" and "SEARCH TRACKS..." or util.clean(state.search):sub(1, 28),
        1, state.search_active and palette.accent or muted)

    add_clicked = button(42, 226, 130, 34, "+ ADD MUSIC", false)
    remove_clicked = button(180, 226, 136, 34, "REMOVE CURRENT", false)

    local list_top = 270
    local list_bottom = height - 68
    local row_height, row_gap = 42, 6
    local visible_rows = math.max(1, math.floor((list_bottom - list_top + row_gap) / (row_height + row_gap)))
    local matches = playlist.search(state, state.search)
    local max_offset = math.max(0, #matches - visible_rows)
    local wheel = ui.scroll()

    if util.hit(mx, my, 40, list_top, sw - 32, list_bottom - list_top) and wheel ~= 0 then
        state.list_offset = math.max(0, math.min(max_offset,
            state.list_offset - math.floor(wheel)))
    else
        state.list_offset = math.max(0, math.min(max_offset, state.list_offset))
    end

    for visible_index = 1, math.min(visible_rows, #matches - state.list_offset) do
        local track_index = matches[state.list_offset + visible_index]
        local y = list_top + (visible_index - 1) * (row_height + row_gap)
        local selected = track_index == current

        rect(40, y, sw - 32, row_height,
            selected and palette.soft or palette.panel)
        if selected then rect(40, y, 3, row_height, palette.accent) end

        text(54, y + 7, string.format("%02d", track_index), 1, muted)
        text(82, y + 7, util.name(tracks[track_index]):sub(1, 25), 1,
            selected and white or palette.foreground)
        text(82, y + 25, selected and "CURRENT TRACK" or "AUDIO FILE", 1, muted)

        if clicked and util.hit(mx, my, 40, y, sw - 32, row_height) then
            ui.set_text_input_active(false)
            state.search_active = false
            library.load(state, track_index, true)
        end
    end

    if #matches == 0 then
        text(54, list_top + 14,
            #tracks == 0 and "YOUR PLAYLIST IS EMPTY" or "NO TRACKS MATCH",
            1, muted)
    end

    clear_clicked = button(42, height - 58, sw - 36, 32, "CLEAR PLAYLIST", false)
    end

    -- Player
    rect(cx, 104, cw, height - 146, palette.panel)
    text(cx + 24, 124, "NOW PLAYING", 2, white)
    text(cx + 24, 151, state.status, 1, muted)

    local cover = math.min(190, math.floor(cw * 0.42), math.max(108, height - 420))
    local cover_x = cx + math.floor((cw - cover) / 2)
    local cover_y = 180

    local has_cover = current > 0
        and artwork.draw(ui, tracks[current], cover_x, cover_y, cover, cover)

    if not has_cover then
        rect(cover_x, cover_y, cover, cover, {9, 13, 21})
        rect(cover_x + 12, cover_y + 12, cover - 24, cover - 24, palette.dark)
        rect(cover_x + 24, cover_y + 24, cover - 48, cover - 48, {15, 21, 32})
        text(cover_x + 37, cover_y + cover * 0.36, "VOID", 3, white)
        text(cover_x + 39, cover_y + cover * 0.55, "PLAYER", 2, palette.accent)

        for i = 0, 5 do
            local bar_height = 8 + ((i * 17 + #tracks * 7) % 40)
            rect(cover_x + 28 + i * 19,
                cover_y + cover - 22 - bar_height, 9, bar_height, palette.accent)
        end
    end

    local title_y = cover_y + cover + 16
    local metadata = current > 0 and require("void.metadata").get(tracks[current]) or nil
    local title = metadata and metadata.title or "NO TRACK SELECTED"
    text(cx + 24, title_y,
        title:sub(1, math.max(18, math.floor(cw / 16))), 2, white)
    text(cx + 24, title_y + 25,
        metadata and (metadata.artist ~= "" and metadata.artist or "LOCAL AUDIO FILE")
            or "ADD MUSIC TO GET STARTED", 1, muted)

    -- Progress
    local bx, by, bw = cx + 24, height - 174, cw - 48
    local ratio = state.duration > 0
        and math.min(1, state.position / state.duration) or 0

    rect(bx, by, bw, 5, palette.border)
    if ratio > 0 then rect(bx, by, math.floor(bw * ratio), 5, palette.accent) end
    text(bx, by + 14, util.time_text(state.position), 1, muted)

    local total = util.time_text(state.duration)
    text(bx + bw - #total * 8, by + 14, total, 1, muted)

    -- Transport
    local cy = height - 112
    local mid = cx + math.floor(cw / 2)
    local prev_clicked = button(mid - 118, cy, 54, 42, "PREV", false)
    local playback_state = player:state()
    local play_clicked = button(mid - 54, cy - 4, 108, 50,
        playback_state == 1 and "PAUSE" or "PLAY", true)
    local next_clicked = button(mid + 64, cy, 54, 42, "NEXT", false)

    local shuffle_clicked = button(cx + 24, height - 62, 94, 32,
        state.shuffle and "SHUFFLE ON" or "SHUFFLE", state.shuffle)
    local repeat_clicked = button(cx + 128, height - 62, 94, 32,
        ({[0]="REPEAT OFF",[1]="REPEAT ONE",[2]="REPEAT ALL"})[state.repeat_mode or 0],
        (state.repeat_mode or 0) ~= 0)

    text(cx + cw - 210, height - 57, "VOLUME", 1, muted)
    local vx, vy = cx + cw - 142, height - 53
    rect(vx, vy, 112, 5, palette.border)
    rect(vx, vy, math.floor(112 * volume), 5, palette.accent)

    if clicked then
        if search_hover then
            ui.set_text_input(state.search)
            ui.set_text_input_active(true)
            state.search_active = true
        else
            if state.search_active then
                ui.set_text_input_active(false)
                state.search_active = false
            end

            if sidebar_clicked then
                state.sidebar_visible = not sidebar_visible
                state.search_active = false
                ui.set_text_input_active(false)
            elseif theme_clicked then
                theme_module.toggle(theme)
            elseif add_clicked then
                ui.open_files()
            elseif remove_clicked then
                if current > 0 then
                    playlist.remove(state, current)
                    state.list_offset = 0
                end
            elseif clear_clicked then
                if #tracks > 0 and ui.confirm("VOID PLAYER", "Clear the entire playlist?") then
                    playlist.clear(state)
                end
            elseif prev_clicked then
                library.previous(state)
            elseif play_clicked then
                if current == 0 and #tracks > 0 then
                    library.load(state, 1, true)
                elseif playback_state == 1 then
                    player:pause()
                else
                    player:play()
                end
            elseif next_clicked then
                library.next(state, false)
            elseif shuffle_clicked then
                state.shuffle = not state.shuffle
                player:set_shuffle(state.shuffle)
            elseif repeat_clicked then
                state.repeat_mode = ((state.repeat_mode or 0) + 1) % 3
                player:set_repeat(false)
            elseif util.hit(mx, my, bx, by - 10, bw, 24) and state.duration > 0 then
                state.seek_dragging = mouse_down
                local amount = math.max(0, math.min(1, (mx - bx) / bw))
                state.position = math.floor(state.duration * amount)
                player:set_position_ms(state.position)
            elseif util.hit(mx, my, vx, vy - 10, 112, 24) then
                state.volume_dragging = mouse_down
                state.volume = math.max(0, math.min(1, (mx - vx) / 112))
                player:set_volume(state.volume)
            end
        end
    end

    if state.seek_dragging then
        if mouse_down and state.duration > 0 then
            local amount = math.max(0, math.min(1, (mx - bx) / bw))
            state.position = math.floor(state.duration * amount)
            player:set_position_ms(state.position)
        else
            state.seek_dragging = false
        end
    end

    if state.volume_dragging then
        if mouse_down then
            state.volume = math.max(0, math.min(1, (mx - vx) / 112))
            player:set_volume(state.volume)
        else
            state.volume_dragging = false
        end
    end

    ui.present()
end

return M
