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

- [x] Open multiple local audio files and add them to the queue (initial GTK interface).
- [x] Play, pause, stop, previous and next (basic GStreamer controls; repeat/shuffle integration pending).
- [ ] Seek, duration and volume.
- [ ] Shuffle, repeat-one and repeat-all.
- [ ] Search, remove the current track, and clear the playlist.
- [x] Restore a previous session and save it on exit (initial GTK lifecycle wiring).
- [ ] Keep up to 50 recent tracks and offer to restore them (history is recorded on playback; restore UI pending).
- [ ] Persist theme, volume, shuffle and repeat preferences (volume is wired; theme/shuffle/repeat UI wiring pending).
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

The optional `desktop` feature includes a GStreamer `playbin` audio backend
with open, play, pause, stop, volume, seeking, position/duration queries, and
non-blocking end-of-stream/error polling.

The persistence layer reads and writes the existing `settings.json`,
`session.json`, and `recent_tracks.json` formats in the Linux user data
directory (`$XDG_DATA_HOME/Iceveil Studios/VOID Player`, or
`~/.local/share/Iceveil Studios/VOID Player`). Writes use a temporary file
and atomic rename. Session and recent-track restoration skip paths that no
longer exist, and recent history is capped at 50 unique tracks. Session restore on startup, session save on queue/selection changes and window
close, volume preference loading/saving, and recent-track recording on playback
are now connected to the initial GTK application. The recent-history restore
prompt and controls for theme, shuffle, and repeat remain pending.

The initial GTK4/libadwaita application shell is now available with a
multi-file picker, playlist selection, basic previous/next navigation,
play/pause/stop controls, and a volume slider connected to GStreamer. This is
an integration milestone, not yet a complete feature-parity release.

## Development checks

Run the toolkit-independent tests:

```bash
cargo test --manifest-path linux-native/Cargo.toml
```

Compile the desktop integration (requires GTK4, libadwaita and GStreamer
development packages from the Linux distribution):

```bash
cargo check --manifest-path linux-native/Cargo.toml --features desktop
cargo run --manifest-path linux-native/Cargo.toml --features desktop
```

No existing source files, Windows build files, or legacy Python reference files
are removed or modified by this Linux-only work.
