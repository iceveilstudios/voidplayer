# VOID Player Lua Runtime

The Lua desktop application is being built as the replacement frontend for the original Python + PySide6 application.

## Current status

- Lua 5.4.9 is embedded and linked statically.
- The built-in `void` module exposes the C/C++ audio engine.
- The built-in `ui` module exposes the SDL3 window, renderer, mouse input and native file picker.
- `lua/main.lua` now contains the first interactive desktop player screen.
- The old Python application remains intact until the Lua version reaches feature parity.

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

## Lua modules

### `void`

The audio module creates native player objects:

```lua
local void = require("void")
local player, error_message = void.create_player()

if not player then
    error(error_message)
end

player:set_volume(0.8)
player:load("music/example.ogg")
player:play()
```

Player objects expose playback state, seeking, volume, queue navigation, shuffle and repeat.

### `ui`

The UI module wraps SDL3 and is intended to be called from the Lua application loop:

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
