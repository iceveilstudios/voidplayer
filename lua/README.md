# VOID Player Lua Runtime

The Lua desktop application is being built as the replacement frontend for the original Python + PySide6 application.

## Current status

- Lua 5.4.9 is embedded and linked statically.
- The built-in `void` module exposes the C/C++ audio engine.
- The built-in `ui` module exposes the SDL3 window, renderer, mouse input and native file picker.
- `lua/main.lua` is the bootstrap entry point; the desktop application is split into reusable Lua modules under `lua/void/`.
- The old Python application remains intact until the Lua version reaches feature parity.

## Lua application structure

| File | Responsibility |
| --- | --- |
| `lua/main.lua` | Resolves the local Lua module path and starts the application. |
| `lua/void/app.lua` | Initializes the native player and owns the main event loop. |
| `lua/void/screen.lua` | Draws the library, player controls and playback progress. |
| `lua/void/library.lua` | Manages the track list, loading and queue navigation. |
| `lua/void/theme.lua` | Four dark/light blue/red palettes. |
| `lua/void/history.lua` | Recent tracks and session persistence using JSON files. |
| `lua/void/json.lua` | Small dependency-free JSON encoder/decoder. |
| `lua/void/settings.lua` | Theme and playback preference defaults/normalization. |
| `lua/void/metadata.lua` | Filename-based title/artist fallback; native tag extraction is pending. |
| `lua/void/artwork.lua` | Artwork interface/cache placeholder until SDL texture decoding is exposed. |
| `lua/void/playlist.lua` | Search and playlist removal/clear operations. |
| `lua/void/dialogs.lua` | Dialog action boundary for future native confirmation UI. |
| `lua/void/util.lua` | Shared drawing, hit-testing, filename and time helpers. |

The modules are plain Lua files. They do not introduce another runtime or external Lua dependency.

## Build

The root CMake project downloads Lua 5.4.9 and SDL3 release 3.4.22, then builds both as static libraries.

From the repository root:

```bash
cmake -S . -B build/native-engine -DCMAKE_BUILD_TYPE=Release
cmake --build build/native-engine --config Release --parallel 2
```

Run the desktop player:

```bash
./build/native-engine/bin/Release/void-player
```

On Windows, run `build/native-engine/bin/Release/void-player.exe`.

Check the executable version and Lua syntax without opening a window:

```bash
./build/native-engine/bin/Release/void-player --version
./build/native-engine/bin/Release/void-player --check-script lua/main.lua
```

## Built-in Lua modules

### `void`

The native audio module creates player objects:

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

Player objects expose playback state, seeking, volume, queue navigation, shuffle and repeat.

### `ui`

The native UI module wraps SDL3 and is called from the Lua application loop:

- `ui.open(title, width, height)`
- `ui.poll()`
- `ui.mouse()`
- `ui.size()`
- `ui.begin_frame(r, g, b)`
- `ui.rect(x, y, width, height, r, g, b, a)`
- `ui.text(x, y, text, scale, r, g, b, a)`
- `ui.present()`
- `ui.open_files()`
- `ui.take_files()`
- `ui.close()`

The renderer currently uses SDL3's lightweight debug font. Accented Latin characters are transliterated for this font; a scalable Unicode font and embedded-cover rendering still require a future native rendering pass.

## Migration still in progress

A static integration audit was performed against the exported C++ player methods and SDL3 UI functions: all Lua player method calls match the native binding, and all Lua `require` paths resolve to files in this branch. The repeat modes are handled by Lua without enabling the native engine repeat flag, whose current behavior repeats the active track. Runtime execution and Windows/Linux compilation still need to be verified by the platform builds.\n\nThe Lua frontend currently covers basic local playback and queue interaction. Recent history and session persistence are now handled by Lua JSON modules. The playlist module is wired to the UI with text search, mouse-wheel scrolling, current-track removal, and a confirmation prompt before clearing the queue. Metadata currently falls back to the filename; embedded tag extraction and cover decoding still need native support. The SDL3 binding now exposes text input, mouse-wheel scrolling, native confirmation dialogs, and UTF-8-safe file persistence. Embedded tags and cover decoding still need native support. Python stays intact until feature parity and Windows/Linux runtime tests are complete. The existing Python frontend and its dependencies must not be removed until those features are implemented and tested on both Windows and Linux.
