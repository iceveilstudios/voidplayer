# VOID PLAYER

A lightweight, offline-first desktop music player by Iceveil Studios/thighito.

**Version:** 0.5.0  
**Platforms:** Windows x64 and Linux x86_64  
**Native engine:** C + GStreamer on Linux; C + miniaudio on Windows  
**Interface and complementary features:** Python + PySide6  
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

## Architecture

The **VOID Engine** is the native playback layer written in C. Linux uses GStreamer for decoding, playback, seeking and audio output through the system's selected audio backend. Windows continues to use miniaudio.

The Python layer remains responsible for the PySide6 interface, local history, session persistence and artwork/metadata processing. Python communicates with the native engine through a small C API exposed by a DLL/shared library and loaded with ctypes. The native engine also owns the active queue and decides track selection, next/previous navigation, shuffle and repeat. Python mirrors the queue for the interface and JSON session storage.

The native library keeps the same C API on both platforms. When the native library is not present, Python keeps a compatibility fallback for playback and queue operations.

The native engine currently handles:

- MP3
- WAV
- FLAC
- OGG/Vorbis

Files outside that decoder set, including M4A, AAC, Opus and WMA, use the Qt Multimedia fallback for compatibility. Their availability depends on the operating-system backend and installed codecs.

## Requirements

For running the application:

- Python 3.10+
- PySide6
- Mutagen

For building the native engine:

- CMake 3.20+
- A C compiler (Visual Studio Build Tools on Windows; GCC or Clang on Linux)
- Git, so CMake can fetch the pinned miniaudio source on Windows
- Linux: pkg-config, GStreamer 1.18+ development files and GStreamer base-plugin development files

For Linux playback, install GStreamer runtime libraries and the base/good plugin sets. Additional codecs depend on the installed GStreamer plugins.

## Build the native engine on Windows

From the repository root:

```powershell
cmake -S . -B build/native-engine -A x64
cmake --build build/native-engine --config Release
```

The DLL is generated at:

```text
build/native-engine/native/Release/void_engine.dll
```

Install the Python dependencies and run the application:

```powershell
python -m pip install -r requirements.txt
python main.py
```

The Windows GitHub Actions workflow performs these steps and packages the application as a single `VOID-PLAYER.exe`. The Linux workflow builds both a Debian `.deb` package using the GStreamer engine and the temporary AppImage using the previous miniaudio engine. Both workflows are triggered manually from the Actions page.

## Build the native engine on Linux

From the repository root, install the GStreamer development packages first. The default Linux backend is GStreamer:

```bash
sudo apt install build-essential cmake pkg-config libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev
cmake -S . -B build/native-engine -DCMAKE_BUILD_TYPE=Release
cmake --build build/native-engine --config Release --parallel 2
```

The shared library is generated at:

```text
build/native-engine/native/Release/libvoid_engine.so
```

Install the Python dependencies and run the application:

```bash
python3 -m pip install -r requirements.txt
python3 main.py
```

The Linux workflow compiles and validates the GStreamer engine, packages a GStreamer-based `.deb`, and separately builds the existing miniaudio-based AppImage as a temporary fallback. The `.deb` installs the application under `/opt/void-player`, adds a launcher and desktop entry, and declares the GStreamer runtime packages as dependencies. Download the `VOID-PLAYER-deb-amd64` artifact from the successful GitHub Actions run. The workflow is triggered manually; it does not run on every push.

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
├── native/
│   ├── void_engine.c
│   ├── void_engine_gstreamer.c
│   └── void_engine.h
├── packaging/
│   └── linux/
├── void_player/
│   ├── __init__.py
│   ├── app.py
│   ├── artwork.py
│   ├── history.py
│   ├── native_engine.py
│   ├── player.py
│   └── window.py
├── CMakeLists.txt
├── main.py
└── requirements.txt
```

## Planned

Richer metadata display, visualizers, lyrics, global shortcuts and system-tray integration.

## Third-party components

Windows uses [miniaudio](https://github.com/mackron/miniaudio), pinned to version 0.11.26 and fetched by CMake at build time. Linux uses [GStreamer](https://gstreamer.freedesktop.org/). miniaudio is available under public-domain or MIT No Attribution terms.

## License

To be defined by the project maintainers.
