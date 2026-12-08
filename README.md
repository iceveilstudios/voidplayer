# VOID PLAYER

A lightweight, offline-first desktop music player by Iceveil Studios/thighito.

**Version:** 0.5.0  
**Platforms:** Windows x64 and Linux x86_64  
**Native engine:** C + C++ + miniaudio  
**Current interface:** Lua native runtime (migration in progress); Python + PySide6 is deprecated legacy  
**Metadata and artwork:** Mutagen

## Current features

- Open and queue multiple local audio files
- Add more tracks without replacing the current queue
- Playlist with embedded album artwork
- Play, pause, previous and next track controls
- Shuffle playback
- Repeat the current track
- Automatically advance when a track ends
- Restore the previous queue and current track on next launch
- Persist queue, selected track and playback modes locally
- Keep a recent-track list for compatibility with earlier versions
- Automatically skip tracks that have been moved or deleted
- Seek through the current track and control volume
- Display filename and playback duration
- Extract the dominant artwork color for the interface accents

Music files stay on the user's device. Session and recent-track data are stored locally as JSON in the application's data directory. The session stores file paths, so a track may no longer be available if it is moved or deleted.

When a track has no embedded artwork, VOID PLAYER uses its default red accent.

## Lua desktop migration

The new native desktop frontend is being built with embedded Lua 5.4, SDL3 and a statically linked FFmpeg audio-decoding fallback. Lua owns the screen layout, playlist interactions, playback controls and application flow. A small C++ SDL3 bridge provides window creation, rendering, mouse input and native multi-file dialogs. SDL3 is pinned to release 3.4.22 and linked statically into the new executable.

The first Lua screen includes a local audio file picker, playlist selection, play/pause, previous/next, seeking, volume, shuffle, repeat and a blue/red accent switch. The current rendering layer uses SDL's built-in debug bitmap font as a lightweight first pass; a dedicated production font and the remaining library features are follow-up work.

The Python + PySide6 application is deprecated and retained as a legacy implementation. Its files remain in the repository for reference and compatibility while Lua reaches feature parity. New application features belong in the Lua runtime; the Python frontend is maintenance-only.

## Architecture

The **VOID Engine** uses C for the miniaudio playback layer and C++ for the internal queue-navigation logic. The C layer handles audio output, playback state and the existing miniaudio decoders. The native Lua executable also links an FFmpeg-backed streaming decoder as a fallback for formats outside miniaudio’s built-in decoder set. The C++ layer handles next/previous selection, shuffle and repeat decisions.

The deprecated Python layer contains the previous PySide6 interface, local history, session persistence and artwork/metadata processing. These features are being migrated to Lua; Python is retained as legacy code and receives no new application features. Python communicates with the native engine through the same small C API exposed by a DLL/shared library and loaded with ctypes. The C++ implementation stays behind that boundary, so the Python API and ctypes integration do not need C++ changes. The native engine also owns the active queue and decides track selection, next/previous navigation, shuffle and repeat. Python mirrors the queue for the interface and JSON session storage.

The native engine owns queue storage, while the C++ module decides queue navigation and shuffle/repeat behavior. When the native library is not present, Python keeps a compatibility fallback for those operations.

The native engine currently handles:

- MP3
- WAV
- FLAC
- OGG/Vorbis

Files outside that decoder set, including M4A, AAC, Opus and WMA, use the Qt Multimedia fallback for compatibility. Their availability depends on the operating-system backend and installed codecs.

## Lua runtime (migration in progress)

A native Lua runtime is being introduced alongside the existing desktop application. It embeds Lua 5.4.9 as a static library and links a static copy of the C/C++ audio engine into the `void-player` executable. Lua scripts access playback through the built-in `void` module.

The deprecated Python + PySide6 frontend remains available as a legacy build while its features are migrated. The C# **VOID Performance** subsystem is compiled with .NET 10 NativeAOT as an experimental static library and linked into the native `void-player` executable through a C ABI. Its Lua `performance` module exposes process metrics and cache-memory reservations. Native C/C++ callers can submit bounded CPU and disk callbacks through the C ABI; the smoke test exercises those callbacks. Keep this work away from the real-time audio callback.

NativeAOT officially documents shared libraries as the supported library model; static-library integration is experimental and requires explicit runtime/framework link inputs plus a platform initialization symbol. The CMake project resolves those inputs separately for Windows and Linux. A successful build and runtime smoke test on both platforms are still required before calling this integration validated. The goal is to keep the managed code inside the final native executable without a separately installed .NET runtime.

Build the Lua runtime with the same CMake commands below. The executable is generated at:

- Windows: `build/native-engine/bin/Release/void-player.exe`
- Linux: `build/native-engine/bin/Release/void-player`

The Lua frontend is compiled into the executable as embedded resources, so the distributed runtime does not need a `lua/` folder beside the binary. The native Lua target also uses statically linked FFmpeg libraries; distribute the matching `VOID-PLAYER-FFmpeg-LGPL-relink-*` compliance artifact alongside each native executable so users receive the corresponding LGPL materials. The `lua/` directory remains in the repository as editable source and is embedded again whenever the project is rebuilt. A custom Lua script path can still be passed explicitly for development. Use `--version` to print the runtime version. Use `--check-runtime` to test the native runtime modules and performance exports. The Windows and Linux workflows remain manual and compile the runtime; the packaged desktop artifacts remain on the existing Python interface until the GUI migration is complete.

## Requirements

For running the legacy application:

- Python 3.10+
- PySide6
- Mutagen

For building the native runtime:

- CMake 3.20+
- A 64-bit C and C++ compiler (Visual Studio Build Tools on Windows; GCC/G++ or Clang on Linux)
- Git, so CMake can fetch the pinned miniaudio source
- .NET 10 SDK and the NativeAOT toolchain
- Clang and zlib development headers on Linux

## Build the native engine on Windows

From the repository root:

```powershell
# Bootstrap vcpkg once, then point CMake at that checkout.
git clone https://github.com/microsoft/vcpkg.git C:/vcpkg
git -C C:/vcpkg checkout b108317a9117d36182ce050ddd3ffba94dd2b7c6
C:/vcpkg/bootstrap-vcpkg.bat -disableMetrics

cmake -S . -B build/native-engine -A x64 -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static-md
cmake --build build/native-engine --config Release --parallel 2
```

The DLL is generated at:

```text
build/native-engine/native/Release/void_engine.dll
```

Install the Python dependencies and run the legacy application:

```powershell
python -m pip install -r requirements.txt
python main.py
```

The Windows GitHub Actions workflow performs these steps and packages the legacy application as a single `VOID-PLAYER.exe`. The Lua native executable is a separate artifact. The workflow is triggered manually. The current NativeAOT integration uses the MSVC dynamic CRT (/MD), so Windows installations may also need the Microsoft Visual C++ 2015–2022 Redistributable.

## Build the native engine on Linux

From the repository root:

```bash
# Bootstrap vcpkg once, then point CMake at that checkout.
git clone https://github.com/microsoft/vcpkg.git ~/vcpkg
git -C ~/vcpkg checkout b108317a9117d36182ce050ddd3ffba94dd2b7c6
~/vcpkg/bootstrap-vcpkg.sh -disableMetrics

cmake -S . -B build/native-engine -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=~/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-linux
cmake --build build/native-engine --config Release --parallel 2
```

The shared library is generated at:

```text
build/native-engine/native/Release/libvoid_engine.so
```

Install the Python dependencies and run the legacy application:

```bash
python3 -m pip install -r requirements.txt
python3 main.py
```

The Linux GitHub Actions workflow builds the native library, packages the legacy Python interface and creates a portable x86_64 AppImage. It is triggered manually; it does not run on every push.

## Run the Python interface

Create a virtual environment:

```bash
python -m venv .venv
```

Activate it:

**Windows**
```powershell
.venv\\Scripts\\Activate.ps1
```

**Linux**
```bash
source .venv/bin/activate
```

Install and run:

```bash
python -m pip install -r requirements.txt
python main.py
```

When a native engine library is present, the Python player uses it for supported formats. If the native library is not built or a file is not supported by its decoders, playback falls back to Qt Multimedia.

## Project structure

```text
void-player/
├── .github/
│   └── workflows/
│       ├── build-linux.yml
│       └── build.yml
├── cmake/
│   └── NormalizeNativeAotOutput.cmake
├── native/
│   ├── void_engine.c
│   ├── void_engine.h
│   ├── void_lua.cpp
│   ├── void_lua.h
│   ├── void_performance.cpp
│   ├── void_performance.h
│   ├── void_player_main.cpp
│   ├── void_queue.cpp
│   ├── void_ui.cpp
│   └── void_ui.h
├── lua/
│   ├── main.lua
│   └── README.md
├── managed/
│   ├── Void.Managed/
│   │   ├── CpuWorkScheduler.cs
│   │   ├── DiskWorkScheduler.cs
│   │   ├── MemoryBudget.cs
│   │   ├── NativeExports.cs
│   │   ├── PerformanceMonitor.cs
│   │   ├── PerformanceSnapshot.cs
│   │   └── VoidPerformance.cs
│   └── Void.Managed.SmokeTest/
├── packaging/
│   └── linux/
├── void_player/
├── CMakeLists.txt
├── main.py
└── requirements.txt
```

## Planned

Richer metadata display, visualizers, lyrics, global shortcuts and system-tray integration.

## Third-party components

The native engine uses [miniaudio](https://github.com/mackron/miniaudio), pinned to version 0.11.26 and fetched by CMake at build time. miniaudio is available under public-domain or MIT No Attribution terms. The native Lua executable also links [FFmpeg](https://ffmpeg.org), version 9.1, through the pinned vcpkg baseline. Only the LGPL-compatible FFmpeg components are enabled; GPL and nonfree features are not selected. See `licenses/FFmpeg-NOTICE.md` and `licenses/FFmpeg-COPYING.LGPLv2.1`. Because this build statically links FFmpeg, its matching relinking-materials archive must accompany every distributed native executable. The project license is still marked as to be defined; before release, its terms must permit modification of the combined work for users’ own use and reverse engineering for debugging those modifications, as required by LGPLv2.1 section 6. The 90-day Actions compliance artifact is only a CI handoff: maintainers must publish and keep the matching relinking archive available alongside the actual download for as long as that executable is distributed. The new runtime embeds [Lua 5.4.9](https://www.lua.org/ftp/) from the official source archive, pinned by SHA-256 and distributed under the Lua license. The desktop UI uses [SDL3](https://github.com/libsdl-org/SDL), pinned to release 3.4.22 and distributed under the zlib license.

## License

To be defined by the project maintainers.
