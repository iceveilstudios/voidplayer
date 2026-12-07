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
| `lua/void/theme.lua` | Stores the selected theme and its colors. |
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

The first renderer pass uses SDL3's small built-in bitmap debug font. It is deliberately a temporary lightweight renderer; a dedicated scalable font and richer artwork rendering will be added in a later pass.

## Migration still in progress

The Lua frontend currently covers basic local playback and queue interaction. Session persistence, recent history, metadata extraction, embedded artwork, filtering/search, and final packaging are not migrated yet. The existing Python frontend and its dependencies must not be removed until those features are implemented and tested on both Windows and Linux.
