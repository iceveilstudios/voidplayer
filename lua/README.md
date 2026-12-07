# VOID Player Lua Runtime

The Lua migration starts with an embedded Lua 5.4 runtime and a native bridge to the existing C/C++ audio engine.

## Current status

- Lua is embedded into the native executable.
- The Lua standard libraries are opened by the host.
- The built-in `void` module exposes the native playback and queue API.
- Lua scripts are loaded by `void-player`.
- The existing Python application remains untouched while the interface is migrated in stages.

## Build

The root CMake project downloads the pinned Lua 5.4.9 source archive, verifies its SHA-256 checksum and compiles Lua as a static library.

From the repository root:

```bash
cmake -S . -B build/native-engine -DCMAKE_BUILD_TYPE=Release
cmake --build build/native-engine --config Release --parallel 2
```

Run the runtime:

```bash
./build/native-engine/bin/Release/void-player
```

On Windows, run `build/native-engine/bin/Release/void-player.exe`.

Use `--version` to print the runtime version or pass a Lua file path to execute another script.

## Built-in module

Lua scripts can load the `void` module:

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

The player object exposes playback state, seeking, volume, queue navigation, shuffle and repeat.

The UI toolkit, metadata, artwork and persistent session modules are not migrated yet. They will be implemented or integrated in later steps.
