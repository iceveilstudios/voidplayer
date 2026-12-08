# VOID PLAYER — Rust Experiment (Linux)

This directory contains an isolated Rust prototype. It is a benchmark, not a replacement for the current VOID PLAYER implementation.

## Prototype scope

- GTK4 + libadwaita desktop window
- GStreamer playback pipeline
- Open a local audio file
- Play, pause and stop
- Volume control

Playlist management, metadata/artwork, seeking, shuffle/repeat, history and Windows support are intentionally out of scope for this first benchmark.

## System requirements (Linux Mint 22.x / Ubuntu 24.04)

Install the native development libraries and GStreamer plugins:

```bash
sudo apt update
sudo apt install build-essential pkg-config cargo rustc \
  libgtk-4-dev libadwaita-1-dev \
  libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev \
  gstreamer1.0-plugins-good gstreamer1.0-plugins-bad \
  gstreamer1.0-libav
```

The GStreamer plugins provide codec support at runtime. Additional plugins may be needed for less common formats.

## Build and run

From the repository root:

```bash
cd rust-experiment
cargo run
```

Optimized build:

```bash
cargo build --release
./target/release/void-player-rust-experiment
```

The optimized profile enables thin LTO, one codegen unit and symbol stripping. The final executable still dynamically uses system GTK/GStreamer libraries; executable size alone is not the same as total installed footprint.

## Benchmark notes

Compare this prototype with the existing Linux build using equivalent conditions:

1. Measure cold startup more than once and compare the median.
2. Measure idle RAM after the UI settles.
3. Measure RAM during playback of the same audio file.
4. Record executable size and the additional system dependencies separately.
5. Check playback stability and supported formats.

Do not compare this deliberately smaller prototype's feature count or total dependency footprint with the complete player as if they were equivalent releases.
