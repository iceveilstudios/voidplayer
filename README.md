# VOID PLAYER

A lightweight, offline-first desktop music player by Iceveil Studios.

**Version:** 0.5.0  
**Platforms:** Windows x64 and Linux x86_64  
**Primary runtime:** C + C++ + Lua 5.4  
**Desktop layer:** SDL3  
**Audio:** miniaudio with an FFmpeg decoding fallback

## Native application

The native Lua executable is the intended primary desktop application. Lua owns the application flow, library, playlist, playback controls, settings and local session/history. The C++ bridge exposes the SDL3 window, renderer, input, file picker and filesystem operations.

The executable embeds Lua and the project scripts. Users do not need Python or a separate Lua installation, and the distributed executable does not need a lua/ directory next to it.

The audio engine uses miniaudio first and falls back to FFmpeg for files it cannot decode directly. FFmpeg is built with the LGPL-compatible avcodec, avformat, swresample and swscale features. Its metadata reader handles container tags, and its image decoder extracts embedded album art for the SDL renderer. The metadata and artwork integration has been added on this branch but still needs Windows and Linux build/runtime validation.

### Current Lua features

- Open and queue local audio files
- Play, pause, stop, previous and next
- Shuffle and repeat-one/repeat-all modes
- Seek and volume control
- Search, remove and clear playlist entries
- Save and restore the current session and settings as local JSON
- Keep a recent-track list
- Read title, artist and album tags through FFmpeg, with a filename fallback
- Decode and display embedded cover art, with a lightweight native texture cache
- Switch between dark/light and blue/red themes

The current SDL renderer is still an early UI pass and uses SDL's built-in debug bitmap font. A dedicated font, visualizer, lyrics, keyboard shortcuts and system-tray support remain planned.

## Architecture

- **Lua 5.4:** application logic, UI layout, playlist, history, settings and metadata presentation.
- **C:** miniaudio playback layer and low-level audio state.
- **C++:** native engine queue, SDL3 bridge, FFmpeg decoder/metadata/artwork bridge and file operations.
- **miniaudio + FFmpeg:** audio output/decoding. FFmpeg also reads media tags and decodes embedded artwork.
- **SDL3:** native window, rendering, pointer/keyboard input and file dialogs.
- **C# / VOID Performance:** the managed implementation remains in managed/, but the current executable still links the native C++ fallback in native/void_performance_fallback.cpp. NativeAOT integration is not yet connected to this CMake build and must not be treated as completed.

## Python legacy frontend

The previous Python + PySide6 application remains in main.py and void_player/ as a reference implementation while the native runtime is validated. It is no longer the intended release frontend and the Windows/Linux release workflows package the native Lua executable instead.

To run the legacy interface manually, install Python 3.10+, then:

```bash
python -m pip install -r requirements.txt
python main.py
```

Do not remove the legacy files or requirements.txt until the native executable has been built and tested on both Windows and Linux and the maintainers explicitly decide to retire the reference frontend.

## Build the native runtime

Requirements:

- CMake 3.20 or newer
- A 64-bit C/C++ toolchain (Visual Studio Build Tools on Windows; GCC/G++ or Clang on Linux)
- Git
- vcpkg at the pinned baseline shown below
- Network access during the first configure/build to fetch the pinned Lua, SDL3, miniaudio and FFmpeg sources

The GitHub Actions workflows are manual-only (workflow_dispatch). They are not triggered by ordinary pushes.

### Windows x64

```powershell
git clone https://github.com/microsoft/vcpkg.git C:/vcpkg
git -C C:/vcpkg checkout b108317a9117d36182ce050ddd3ffba94dd2b7c6
C:/vcpkg/bootstrap-vcpkg.bat -disableMetrics

cmake -S . -B build/native-engine -A x64 -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static-md
cmake --build build/native-engine --config Release --parallel 2

build/native-engine/bin/Release/void-player.exe --version
build/native-engine/bin/Release/void-player.exe --check-runtime
build/native-engine/bin/Release/void-player.exe --check-script lua/main.lua
```

The native executable is generated at build/native-engine/bin/Release/void-player.exe.

The Windows workflow uploads VOID-PLAYER-windows-x64 with the executable and FFmpeg notices. Windows uses the MSVC dynamic CRT (/MD), so a clean Windows machine may also need the Microsoft Visual C++ 2015–2022 Redistributable.

### Linux x86_64

```bash
git clone https://github.com/microsoft/vcpkg.git ~/vcpkg
git -C ~/vcpkg checkout b108317a9117d36182ce050ddd3ffba94dd2b7c6
~/vcpkg/bootstrap-vcpkg.sh -disableMetrics

cmake -S . -B build/native-engine \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
  -DCMAKE_TOOLCHAIN_FILE=~/vcpkg/scripts/buildsystems/vcpkg.cmake \
  -DVCPKG_TARGET_TRIPLET=x64-linux

cmake --build build/native-engine --config Release --parallel 2

./build/native-engine/bin/Release/void-player --version
./build/native-engine/bin/Release/void-player --check-runtime
./build/native-engine/bin/Release/void-player --check-script lua/main.lua
```

The native ELF executable is generated at build/native-engine/bin/Release/void-player. The manual Linux workflow also creates an AppImage and bundles the executable's shared-library dependencies into its AppDir.

## Project structure

```text
void-player/
├── .github/workflows/       # Manual Windows and Linux builds
├── cmake/                   # CMake helpers, including Lua embedding
├── licenses/                # FFmpeg LGPL notices
├── lua/                     # Embedded Lua application sources
├── managed/                 # Experimental C# VOID Performance sources
├── native/                  # C/C++ engine, SDL3 and FFmpeg bridges
├── packaging/linux/         # AppImage desktop entry and icon
├── void_player/             # Deprecated Python reference frontend
├── CMakeLists.txt
├── main.py                  # Legacy Python entry point
├── requirements.txt         # Legacy Python dependencies
├── vcpkg.json
└── vcpkg-configuration.json
```

## Third-party components and distribution notes

The native runtime embeds Lua 5.4.9 and links SDL3 statically. It also uses miniaudio and FFmpeg 9.1 through the pinned vcpkg baseline.

FFmpeg is statically linked and built without the GPL or nonfree feature sets. See licenses/FFmpeg-NOTICE.md and licenses/FFmpeg-COPYING.LGPLv2.1. Each distributed executable must be accompanied by its matching FFmpeg LGPL relinking materials. The CI artifact is only a temporary handoff; maintainers must keep the matching archive available alongside the actual download for as long as that executable is distributed. The project's own license is still to be defined, and its terms must be checked against the LGPLv2.1 obligations before release.

## License

To be defined by the project maintainers.
