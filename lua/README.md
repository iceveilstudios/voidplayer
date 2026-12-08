# VOID Player Lua Runtime

This is the primary desktop frontend under migration from the legacy Python + PySide6 application.

## Runtime

- Lua 5.4.9 is compiled and linked statically.
- Project Lua files are embedded in the native executable.
- The void module exposes the native audio engine.
- The ui module exposes SDL3 rendering, input, native file dialogs, filesystem access and embedded-cover rendering.
- The media module reads container metadata through FFmpeg.
- FFmpeg decodes supported audio formats and embedded album artwork.
- The old Python application remains in the repository as a reference until Windows and Linux validation is complete.

## Lua application structure

| File | Responsibility |
| --- | --- |
| lua/main.lua | Starts the application and resolves modules. |
| lua/void/app.lua | Initializes the player and owns the event loop. |
| lua/void/screen.lua | Draws the library, album art, controls and playback progress. |
| lua/void/library.lua | Manages tracks, loading and queue navigation. |
| lua/void/theme.lua | Dark/light blue/red palettes. |
| lua/void/history.lua | Recent tracks and session persistence in JSON. |
| lua/void/json.lua | Dependency-free JSON encoder/decoder. |
| lua/void/settings.lua | Theme, volume, shuffle and repeat preferences. |
| lua/void/metadata.lua | Reads media tags through the native FFmpeg bridge, with filename fallback. |
| lua/void/artwork.lua | Draws embedded cover art through the SDL3 bridge. |
| lua/void/playlist.lua | Search and playlist removal/clear operations. |
| lua/void/dialogs.lua | Confirmation dialog boundary. |
| lua/void/util.lua | Drawing, hit-testing, filename and time helpers. |

## Build

The root CMake project fetches pinned Lua 5.4.9, SDL3 and miniaudio sources. FFmpeg 9.1 is built by the pinned vcpkg manifest with the avcodec, avformat, swresample and swscale features.

Configure and build as described in the root README.md. Run the executable with:

```bash
./build/native-engine/bin/Release/void-player
```

On Windows, use build/native-engine/bin/Release/void-player.exe.

Smoke checks:

```bash
./build/native-engine/bin/Release/void-player --version
./build/native-engine/bin/Release/void-player --check-runtime
./build/native-engine/bin/Release/void-player --check-script lua/main.lua
```

## Built-in Lua modules

### void

Creates native player objects:

```lua
local audio = require("void")
local player, error_message = audio.create_player()

if not player then
    error(error_message)
end

player:set_volume(0.8)
player:load("music/example.ogg")
player:play()
```

### media

Reads title, artist and album tags using FFmpeg:

```lua
local media = require("media")
local tags = media.metadata("music/example.m4a")
print(tags.title, tags.artist, tags.album)
```

### ui

The SDL3 bridge provides:

- Window creation and event polling
- Drawing rectangles and text
- Mouse and keyboard text input
- Native multi-file audio picker
- Native confirmation dialogs
- UTF-8-safe file reads/writes and directory operations
- ui.draw_cover(path, x, y, width, height) for embedded album art

The cover decoder converts embedded images to a maximum 512×512 RGBA texture and keeps a small native texture cache. Missing cover art falls back to the built-in VOID graphic.

## Validation status

The native metadata and cover-art bridges, embedded Lua scripts and native packaging workflows are implemented in this branch. They still require actual Windows and Linux compilation and runtime tests. The manual GitHub Actions workflows have not been run as part of this change. Keep the Python reference implementation intact until those tests pass.
