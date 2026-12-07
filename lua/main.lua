local void = require("void")
local ui = require("ui")

local opened, open_error = ui.open("VOID PLAYER", 1040, 720)
if not opened then error("could not open VOID PLAYER: " .. tostring(open_error)) end

local player, player_error = void.create_player()
if not player then
    ui.close()
    error("could not initialize audio: " .. tostring(player_error))
end

local tracks, current = {}, 0
local volume, shuffle, repeat_all, red_theme = 0.70, false, false, false
local status = "READY WHEN YOU ARE"
local position, duration = 0, 0

player:set_volume(volume)

local function clean(value)
    return tostring(value):gsub("[^ -~]", "?")
end

local function name(path)
    local normalized = tostring(path):gsub("\\", "/")
    return clean(normalized:match("([^/]+)$") or normalized)
end

local function time_text(ms)
    local total = math.max(0, math.floor((ms or 0) / 1000))
    local minutes, seconds = math.floor(total / 60), total % 60
    if minutes >= 60 then
        local hours = math.floor(minutes / 60)
        return string.format("%02d:%02d:%02d", hours, minutes % 60, seconds)
    end
    return string.format("%02d:%02d", minutes, seconds)
end

local function colors()
    if red_theme then
        return {accent={210,65,78}, dark={80,31,42}, soft={47,28,37}}
    end
    return {accent={75,125,224}, dark={35,57,99}, soft={25,39,62}}
end

local function rect(x,y,w,h,c)
    ui.rect(x,y,w,h,c[1],c[2],c[3],c[4] or 255)
end

local function text(x,y,value,scale,c)
    ui.text(x,y,clean(value),scale or 2,c[1],c[2],c[3],c[4] or 255)
end

local function hit(mx,my,x,y,w,h)
    return mx >= x and my >= y and mx <= x+w and my <= y+h
end

local function button(x,y,w,h,label,active,p,mx,my,clicked)
    local hover = hit(mx,my,x,y,w,h)
    local bg = active and p.dark or {27,37,52}
    if hover then bg = active and p.accent or {43,56,76} end
    rect(x,y,w,h,bg)
    local tw = #label * 16
    text(x + math.max(8,(w-tw)/2), y + (h-16)/2, label, 2, {235,240,248})
    return clicked and hover
end

local function load_track(index, play_now)
    if index < 1 or index > #tracks then return false end
    current = index
    player:queue_set_current(index - 1)
    local ok, message = player:load(tracks[index])
    if not ok then
        status = clean(message or "COULD NOT LOAD TRACK")
        return false
    end
    position, duration = 0, player:duration_ms()
    status = "NOW PLAYING"
    if play_now then player:play() end
    return true
end

local function add_tracks(files)
    local added = 0
    for _, path in ipairs(files) do
        local duplicate = false
        for _, existing in ipairs(tracks) do
            if existing == path then duplicate = true break end
        end
        if not duplicate and player:queue_add(path) then
            tracks[#tracks+1] = path
            added = added + 1
        end
    end
    if added > 0 then
        status = tostring(added) .. " TRACK(S) ADDED"
        if current == 0 then load_track(1, true) end
    end
end

local function next_track(ended)
    local index = player:queue_next(ended or false)
    if index >= 0 then
        load_track(index + 1, true)
    elseif ended then
        player:stop()
        current = 0
        status = "PLAYBACK FINISHED"
    end
end

local function previous_track()
    if #tracks == 0 then return end
    local index = player:queue_previous()
    if index >= 0 then load_track(index + 1, true) end
end

local function frame(mx,my,clicked,width,height)
    local p = colors()
    local muted, white = {126,140,160}, {231,237,246}
    local sx, sw = 24, 310
    local cx, cw = 358, math.max(350,width-386)

    ui.begin_frame(12,16,24)

    text(26,24,"VOID PLAYER",3,white)
    text(28,58,"ICEVEIL STUDIOS / NATIVE AUDIO",1,muted)
    rect(24,82,width-48,1,{42,52,68})

    local theme_clicked = button(width-172,25,142,38,
        red_theme and "RED THEME" or "BLUE THEME",false,p,mx,my,clicked)

    -- Library
    rect(sx,104,sw,height-146,{19,26,38})
    text(42,124,"YOUR LIBRARY",2,white)
    text(42,151,tostring(#tracks).." TRACKS",1,muted)
    rect(42,174,sw-36,1,{44,54,70})
    local add_clicked = button(42,190,sw-36,42,"+ ADD MUSIC",false,p,mx,my,clicked)

    local row_y = 250
    local rows = math.max(1,math.floor((height-360)/49))
    for i=1,math.min(#tracks,rows) do
        local y = row_y+(i-1)*49
        local selected = i==current
        rect(40,y,sw-32,43,selected and p.soft or {25,34,49})
        if selected then rect(40,y,3,43,p.accent) end
        text(54,y+7,string.format("%02d",i),1,muted)
        text(82,y+7,name(tracks[i]):sub(1,23),1,selected and white or {190,200,214})
        text(82,y+25,selected and "CURRENT TRACK" or "AUDIO FILE",1,muted)
        if clicked and hit(mx,my,40,y,sw-32,43) then load_track(i,true) end
    end

    if #tracks==0 then
        text(54,275,"YOUR PLAYLIST IS EMPTY",1,muted)
        text(54,299,"ADD LOCAL AUDIO FILES",1,muted)
    end

    -- Player
    rect(cx,104,cw,height-146,{19,26,38})
    text(cx+24,124,"NOW PLAYING",2,white)
    text(cx+24,151,status,1,muted)

    local cover = math.min(224,math.floor(cw*0.48))
    local cover_x = cx+math.floor((cw-cover)/2)
    local cover_y = 190
    rect(cover_x,cover_y,cover,cover,{9,13,21})
    rect(cover_x+12,cover_y+12,cover-24,cover-24,p.dark)
    rect(cover_x+24,cover_y+24,cover-48,cover-48,{15,21,32})
    text(cover_x+37,cover_y+75,"VOID",3,white)
    text(cover_x+39,cover_y+111,"PLAYER",2,p.accent)
    for i=0,5 do
        local bh=8+((i*17+#tracks*7)%40)
        rect(cover_x+28+i*19,cover_y+cover-38-bh,9,bh,p.accent)
    end

    local title_y=cover_y+cover+22
    local title=current>0 and name(tracks[current]) or "NO TRACK SELECTED"
    text(cx+24,title_y,title:sub(1,math.max(18,math.floor(cw/16))),2,white)
    text(cx+24,title_y+27,current>0 and "LOCAL AUDIO FILE" or "ADD MUSIC TO GET STARTED",1,muted)

    -- Progress
    local bx,by,bw=cx+24,height-174,cw-48
    local ratio=duration>0 and math.min(1,position/duration) or 0
    rect(bx,by,bw,5,{48,58,73})
    if ratio>0 then rect(bx,by,math.floor(bw*ratio),5,p.accent) end
    text(bx,by+14,time_text(position),1,muted)
    local total=time_text(duration)
    text(bx+bw-#total*8,by+14,total,1,muted)

    -- Transport
    local cy=height-112
    local mid=cx+math.floor(cw/2)
    local prev_clicked=button(mid-118,cy,54,42,"PREV",false,p,mx,my,clicked)
    local state=player:state()
    local play_clicked=button(mid-54,cy-4,108,50,state==1 and "PAUSE" or "PLAY",true,p,mx,my,clicked)
    local next_clicked=button(mid+64,cy,54,42,"NEXT",false,p,mx,my,clicked)

    local shuffle_clicked=button(cx+24,height-62,94,32,shuffle and "SHUFFLE ON" or "SHUFFLE",shuffle,p,mx,my,clicked)
    local repeat_clicked=button(cx+128,height-62,94,32,repeat_all and "REPEAT ON" or "REPEAT",repeat_all,p,mx,my,clicked)

    text(cx+cw-210,height-57,"VOLUME",1,muted)
    local vx,vy=cx+cw-142,height-53
    rect(vx,vy,112,5,{48,58,73})
    rect(vx,vy,math.floor(112*volume),5,p.accent)

    if clicked then
        if theme_clicked then
            red_theme=not red_theme
        elseif add_clicked then
            ui.open_files()
        elseif prev_clicked then
            previous_track()
        elseif play_clicked then
            if current==0 and #tracks>0 then
                load_track(1,true)
            elseif player:state()==1 then
                player:pause()
            else
                player:play()
            end
        elseif next_clicked then
            next_track(false)
        elseif shuffle_clicked then
            shuffle=not shuffle
            player:set_shuffle(shuffle)
        elseif repeat_clicked then
            repeat_all=not repeat_all
            player:set_repeat(repeat_all)
        elseif hit(mx,my,bx,by-6,bw,22) and duration>0 then
            local amount=math.max(0,math.min(1,(mx-bx)/bw))
            player:set_position_ms(math.floor(duration*amount))
        elseif hit(mx,my,vx,vy-10,112,24) then
            volume=math.max(0,math.min(1,(mx-vx)/112))
            player:set_volume(volume)
        end
    end

    ui.present()
end

while ui.poll() do
    local mx,my,clicked=ui.mouse()
    local width,height=ui.size()
    local files=ui.take_files()
    if #files>0 then add_tracks(files) end

    if current>0 and player:is_at_end() then next_track(true) end
    if player:state()==1 then
        position=player:position_ms()
        duration=player:duration_ms()
    end

    frame(mx,my,clicked,width,height)
    ui.delay(12)
end

player:stop()
ui.close()
