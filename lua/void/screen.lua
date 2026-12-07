local util = require("void.util")
local theme_module = require("void.theme")

local M = {}

function M.draw(ui, state, theme, mx, my, clicked, width, height)
    local palette = theme_module.colors(theme)
    local muted, white = palette.muted, palette.foreground
    local tracks = state.tracks
    local current = state.current
    local player = state.player
    local volume = state.volume
    local sx, sw = 24, 310
    local cx, cw = 358, math.max(350, width - 386)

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

    ui.begin_frame(table.unpack(palette.background))

    text(26, 24, "VOID PLAYER", 3, white)
    text(28, 58, "ICEVEIL STUDIOS / NATIVE AUDIO", 1, muted)
    rect(24, 82, width - 48, 1, palette.border)

    local theme_clicked = button(width - 172, 25, 142, 38,
        theme.name:upper():gsub("%-", " "), false)

    -- Library
    rect(sx, 104, sw, height - 146, palette.panel)
    text(42, 124, "YOUR LIBRARY", 2, white)
    text(42, 151, tostring(#tracks) .. " TRACKS", 1, muted)
    rect(42, 174, sw - 36, 1, palette.border)
    local add_clicked = button(42, 190, sw - 36, 42, "+ ADD MUSIC", false)

    local row_y = 250
    local rows = math.max(1, math.floor((height - 360) / 49))

    for i = 1, math.min(#tracks, rows) do
        local y = row_y + (i - 1) * 49
        local selected = i == current

        rect(40, y, sw - 32, 43,
            selected and palette.soft or palette.panel)
        if selected then rect(40, y, 3, 43, palette.accent) end

        text(54, y + 7, string.format("%02d", i), 1, muted)
        text(82, y + 7, util.name(tracks[i]):sub(1, 23), 1,
            selected and white or palette.foreground)
        text(82, y + 25, selected and "CURRENT TRACK" or "AUDIO FILE", 1, muted)

        if clicked and util.hit(mx, my, 40, y, sw - 32, 43) then
            require("void.library").load(state, i, true)
        end
    end

    if #tracks == 0 then
        text(54, 275, "YOUR PLAYLIST IS EMPTY", 1, muted)
        text(54, 299, "ADD LOCAL AUDIO FILES", 1, muted)
    end

    -- Player
    rect(cx, 104, cw, height - 146, palette.panel)
    text(cx + 24, 124, "NOW PLAYING", 2, white)
    text(cx + 24, 151, state.status, 1, muted)

    local cover = math.min(224, math.floor(cw * 0.48))
    local cover_x = cx + math.floor((cw - cover) / 2)
    local cover_y = 190

    rect(cover_x, cover_y, cover, cover, {9, 13, 21})
    rect(cover_x + 12, cover_y + 12, cover - 24, cover - 24, palette.dark)
    rect(cover_x + 24, cover_y + 24, cover - 48, cover - 48, {15, 21, 32})
    text(cover_x + 37, cover_y + 75, "VOID", 3, white)
    text(cover_x + 39, cover_y + 111, "PLAYER", 2, palette.accent)

    for i = 0, 5 do
        local bar_height = 8 + ((i * 17 + #tracks * 7) % 40)
        rect(cover_x + 28 + i * 19,
            cover_y + cover - 38 - bar_height, 9, bar_height, palette.accent)
    end

    local title_y = cover_y + cover + 22
    local metadata = current > 0 and require("void.metadata").get(tracks[current]) or nil
    local title = metadata and metadata.title or "NO TRACK SELECTED"
    text(cx + 24, title_y,
        title:sub(1, math.max(18, math.floor(cw / 16))), 2, white)
    text(cx + 24, title_y + 27,
        metadata and (metadata.artist ~= "" and metadata.artist or "LOCAL AUDIO FILE") or "ADD MUSIC TO GET STARTED", 1, muted)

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
        ({[0]="REPEAT OFF",[1]="REPEAT ONE",[2]="REPEAT ALL"})[state.repeat_mode or 0], (state.repeat_mode or 0) ~= 0)

    text(cx + cw - 210, height - 57, "VOLUME", 1, muted)
    local vx, vy = cx + cw - 142, height - 53
    rect(vx, vy, 112, 5, palette.border)
    rect(vx, vy, math.floor(112 * volume), 5, palette.accent)

    if clicked then
        if theme_clicked then
            theme_module.toggle(theme)
        elseif add_clicked then
            ui.open_files()
        elseif prev_clicked then
            require("void.library").previous(state)
        elseif play_clicked then
            if current == 0 and #tracks > 0 then
                require("void.library").load(state, 1, true)
            elseif player:state() == 1 then
                player:pause()
            else
                player:play()
            end
        elseif next_clicked then
            require("void.library").next(state, false)
        elseif shuffle_clicked then
            state.shuffle = not state.shuffle
            player:set_shuffle(state.shuffle)
        elseif repeat_clicked then
            state.repeat_mode = ((state.repeat_mode or 0) + 1) % 3
            player:set_repeat(false)
        elseif util.hit(mx, my, bx, by - 6, bw, 22) and state.duration > 0 then
            local amount = math.max(0, math.min(1, (mx - bx) / bw))
            player:set_position_ms(math.floor(state.duration * amount))
        elseif util.hit(mx, my, vx, vy - 10, 112, 24) then
            state.volume = math.max(0, math.min(1, (mx - vx) / 112))
            player:set_volume(state.volume)
        end
    end

    ui.present()
end

return M
