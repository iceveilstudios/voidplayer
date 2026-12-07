# VOID PLAYER

A lightweight, offline-first desktop music player by Iceveil Studios/thighito.

**Version:** 0.5.0  
**Platforms:** Windows x64 and Linux x86_64  
**Native engine:** C + C++ + miniaudio  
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

The **VOID Engine** uses C for the miniaudio playback layer and C++ for the internal queue-navigation logic. The C layer handles audio output, decoding, seeking and playback state. The C++ layer handles next/previous selection, shuffle and repeat decisions.

The Python layer remains responsible for the PySide6 interface, local history, session persistence and artwork/metadata processing. Python communicates with the native engine through the same small C API exposed by a DLL/shared library and loaded with ctypes. The C++ implementation stays behind that boundary, so the Python API and `ctypes` integration do not need C++ changes. The native engine also owns the active queue and decides track selection, next/previous navigation, shuffle and repeat. Python mirrors the queue for the interface and JSON session storage.

The native engine owns queue storage, while the C++ module decides queue navigation and shuffle/repeat behavior. When the native library is not present, Python keeps a compatibility fallback for those operations.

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
- A C and C++ compiler (Visual Studio Build Tools on Windows; GCC/G++ or Clang on Linux)
- Git, so CMake can fetch the pinned miniaudio source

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

The Windows GitHub Actions workflow performs these steps and packages the application as a single `VOID-PLAYER.exe`. The Linux workflow builds an AppImage with the native `.so` included. Both workflows are triggered manually from the Actions page.

## Build the native engine on Linux

From the repository root:

```bash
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

The Linux GitHub Actions workflow builds the native library, packages the Python interface and creates a portable x86_64 AppImage. It is triggered manually; it does not run on every push.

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

The native engine uses [miniaudio](https://github.com/mackron/miniaudio), pinned to version 0.11.26 and fetched by CMake at build time. miniaudio is available under public-domain or MIT No Attribution terms.

## License

To be defined by the project maintainers.
