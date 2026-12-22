# VOID Player Native — Audio diagnostics

This procedure collects evidence without changing playback buffers or the audio backend.

## 1. Confirm installed GStreamer components

Run:

```bash
gst-inspect-1.0 playbin
gst-inspect-1.0 qtdemux
gst-inspect-1.0 avdec_aac
gst-inspect-1.0 mpg123audiodec
gst-inspect-1.0 flacdec
gst-inspect-1.0 vorbisdec
```

A missing factory means the corresponding plugin/decoder is not installed. Some factory names vary by GStreamer package version.

## 2. Launch with diagnostic logging

Close other VOID Player Native instances, then run:

```bash
VOID_GSTREAMER_TRACE=1 \
GST_DEBUG=3,playbin:6,uridecodebin:6,decodebin:6 \
GST_DEBUG_NO_COLOR=1 \
GST_DEBUG_FILE="$HOME/void-gst-debug.log" \
void-player-native 2>"$HOME/void-engine-trace.log"
```

If the application is not on PATH, replace `void-player-native` with its executable path.

The engine trace records state-change return values and selected bus messages (ERROR, WARNING, EOS, STATE_CHANGED, ASYNC_DONE, STREAM_START and BUFFERING). GStreamer debug output is written separately.

## 3. Reproduction sequence

Use local audio files and note the filename and approximate time of each event:

1. Play an MP3 for at least 30 seconds.
2. Pause, wait five seconds, then resume.
3. Seek forward and backward several times.
4. Switch rapidly between two different tracks (about five switches).
5. Let a track reach its end and observe the next-track behavior.
6. Repeat with WAV, FLAC, OGG and M4A where available.
7. Try one intentionally invalid or truncated audio file.

Do not use a valuable or only copy of a file for the corrupt-file test.

## 4. Share the logs

After closing the application, provide:

- `~/void-engine-trace.log`
- `~/void-gst-debug.log`
- Which format was playing when the sound failed
- Whether the failure happened on initial play, track switch, pause/resume or seek

Logs may contain local file paths and filenames. Review them before sharing and redact anything private.

## Important

Do not increase GStreamer queue/buffer sizes or install extra codec packages yet. First capture the failure with the same package and plugin set that currently exhibits it.
