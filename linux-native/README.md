# VOID Player — Native Linux Prototype

This directory is reserved for the isolated C + GTK4 Linux implementation.

## Baseline audit

The existing application is a PySide6 desktop app. Its main window is implemented in `void_player/window.py`; playback orchestration is in `void_player/player.py`; metadata and artwork extraction are in `void_player/artwork.py`; session/history persistence is in `void_player/history.py`.

The repository already contains a C GStreamer engine in `native/void_engine_gstreamer.c`, with a public API in `native/void_engine.h`. The current Python player uses that native engine for MP3, WAV, FLAC and OGG, while Qt Multimedia is the fallback for M4A, AAC, OPUS and WMA. This fallback must not be removed until equivalent support is implemented and tested.

The current UI also includes four themes, searchable playlists, a collapsible playlist sidebar, recent-track/session restoration, metadata and embedded artwork, seek and volume controls, shuffle, and three repeat modes. These are part of the migration acceptance checklist.

## Visual requirements

- Preserve the existing Void Player identity, proportions, spacing, typography, colors and general two-column composition.
- Keep the four existing themes: dark blue, dark red, light blue and light red.
- Make the now-playing artwork substantially larger than the current 190 × 190 area.
- Replace the two playlist removal buttons with one selection-mode workflow. Every track receives a circular checkbox; the user marks tracks, confirms the operation, and only the selected queue entries are removed. Original audio files must never be deleted.
- Put shuffle and repeat on opposite sides of the previous/play/next controls.
- Do not impose the default GNOME/Adwaita visual style on the application.

## Architecture direction

- Linux UI and application layer: C with GTK4 and custom GTK CSS.
- Linux playback: reuse the existing GStreamer C engine where practical.
- Metadata/artwork: implement and validate a native extraction path before removing Mutagen-dependent behavior.
- Persistence: preserve the existing recent-track and session behavior, including safe handling of unavailable files.
- Packaging: build a native executable and declare system dependencies in the Debian package. Do not bundle an entire Python or Qt runtime.
- Windows remains on its current implementation during this experiment.

## Migration stages

1. Record the current UI and behavior as the reference baseline.
2. Build a GTK4 visual prototype in this directory, without changing the current Python application.
3. Compare the prototype against the reference screenshot and refine layout, spacing, colors and responsive behavior.
4. Connect file selection, playlist management, selection-mode deletion and confirmation.
5. Integrate GStreamer playback, progress, duration, volume, shuffle and repeat behavior.
6. Port metadata, artwork, themes, recent tracks and session restoration.
7. Add a separate Linux-native build/package workflow and test it on Linux Mint and a clean Ubuntu environment.

## Acceptance rule

The existing Python/PySide6 application remains the known-good fallback throughout the experiment. The native version is not considered a replacement until visual comparison, feature tests, audio-format tests, packaging tests and regression checks pass.

No production packaging workflow or existing application source is changed by this planning milestone.