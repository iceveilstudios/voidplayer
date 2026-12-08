# VOID PLAYER — Linux native runtime

This directory is the isolated Linux implementation. It does not replace or
modify the existing cross-platform CMake/Lua runtime, which remains the
Windows path maintained separately.

## Target architecture

- Rust owns the Linux application domain and integration boundaries.
- GTK4 + libadwaita provide the native desktop interface.
- GStreamer provides audio playback, seeking, volume and playback state.
- Existing C/C++ and Lua sources remain intact while feature parity is migrated
  and validated; they are not removed from the shared project as part of this
  Linux-only work.
- Python is not part of the intended Linux release runtime.

## Feature parity checklist

The existing Lua implementation is the behavioral reference. The Linux runtime
must account for all of these before it can replace the current Linux build:

- [ ] Open multiple local audio files and add them to the queue.
- [ ] Play, pause, stop, previous and next.
- [ ] Seek, duration and volume.
- [ ] Shuffle, repeat-one and repeat-all.
- [ ] Search, remove the current track, and clear the playlist.
- [ ] Restore a previous session and save it on exit.
- [ ] Keep up to 50 recent tracks and offer to restore them.
- [ ] Persist theme, volume, shuffle and repeat preferences.
- [ ] Read title, artist and album metadata, with a filename fallback.
- [ ] Display embedded cover art and a fallback graphic.
- [ ] Preserve the four existing themes until a separate visual redesign is agreed.

The old `experiment/rust-linux` prototype is intentionally not used as the
application base: it only demonstrated file opening, play/pause/stop and
volume. Its GTK/GStreamer experiment may be consulted for integration details,
but its reduced feature set is not the target.

## Current implementation

The Rust domain layer contains playlist navigation, duplicate handling,
search, repeat behavior, and settings/session models compatible with the
existing JSON field names.

The optional `desktop` feature now includes a GStreamer `playbin` audio
backend with open, play, pause, stop, volume, seeking, position/duration queries,
and non-blocking end-of-stream/error polling. GTK4 and libadwaita dependencies
remain optional until the actual desktop shell is connected.

## Development checks

Run the toolkit-independent tests:

```bash
cargo test --manifest-path linux-native/Cargo.toml
```

Compile the desktop integration (requires GTK4, libadwaita and GStreamer
development packages from the Linux distribution):

```bash
cargo check --manifest-path linux-native/Cargo.toml --features desktop
```

No existing source files, Windows build files, or legacy Python reference files
are removed or modified by this Linux-only work.
