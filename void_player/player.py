import random
from pathlib import Path

from PySide6.QtCore import QObject, QTimer, QUrl, Signal
from PySide6.QtMultimedia import QAudioOutput, QMediaPlayer

from .native_engine import NativeAudioEngine


NATIVE_AUDIO_FORMATS = {".mp3", ".wav", ".flac", ".ogg"}


class AudioPlayer(QObject):
    position_changed = Signal(int)
    duration_changed = Signal(int)
    playback_state_changed = Signal(object)
    source_changed = Signal(str)
    error_occurred = Signal(str)
    track_ended = Signal()

    def __init__(self, parent=None):
        super().__init__(parent)

        self.audio_output = QAudioOutput(self)
        self.media_player = QMediaPlayer(self)
        self.media_player.setAudioOutput(self.audio_output)

        self.native_engine = NativeAudioEngine.create()
        self._native_active = False
        self._native_state = 0
        self._native_duration = -1
        self._volume = 70
        self._queue = []
        self._queue_index = -1
        self._shuffle_enabled = False
        self._repeat_enabled = False
        self._repeat_mode = 0
        self._native_queue_active = bool(self.native_engine)

        self.native_timer = QTimer(self)
        self.native_timer.setInterval(100)
        self.native_timer.timeout.connect(self._poll_native_engine)
        if self.native_engine:
            self.native_timer.start()

        self.media_player.positionChanged.connect(self._handle_qt_position)
        self.media_player.durationChanged.connect(self._handle_qt_duration)
        self.media_player.playbackStateChanged.connect(self._handle_qt_playback_state)
        self.media_player.errorOccurred.connect(self._handle_error)
        self.media_player.mediaStatusChanged.connect(self._handle_media_status)

    def open_file(self, file_path: str) -> None:
        path = Path(file_path).expanduser().resolve()
        if not path.is_file():
            self.error_occurred.emit("Não foi possível encontrar o arquivo selecionado.")
            return

        if (
            self.native_engine
            and path.suffix.lower() in NATIVE_AUDIO_FORMATS
            and self.native_engine.load(str(path))
        ):
            self.media_player.stop()
            self._native_active = True
            self._native_state = 0
            self._native_duration = -1
            self.source_changed.emit(str(path))
            self.native_engine.set_volume(self._volume)
            if self.native_engine.play():
                self._poll_native_engine()
                return

            self._native_active = False
            self.error_occurred.emit(self.native_engine.last_error)

        if self.native_engine:
            self.native_engine.stop()

        self.media_player.stop()
        self._native_active = False
        self.media_player.setSource(QUrl.fromLocalFile(str(path)))
        self.source_changed.emit(str(path))
        self.media_player.play()

    def play(self) -> None:
        if self._native_active and self.native_engine:
            if not self.native_engine.play():
                self.error_occurred.emit(self.native_engine.last_error)
            return
        self.media_player.play()

    def pause(self) -> None:
        if self._native_active and self.native_engine:
            self.native_engine.pause()
            self._poll_native_engine()
            return
        self.media_player.pause()

    def toggle_playback(self) -> None:
        if self._native_active and self.native_engine:
            if self.native_engine.state() == 1:
                self.pause()
            else:
                self.play()
            return

        if self.media_player.isPlaying():
            self.pause()
        else:
            self.play()

    def set_position(self, position: int) -> None:
        if self._native_active and self.native_engine:
            self.native_engine.set_position(position)
            self._poll_native_engine()
            return
        self.media_player.setPosition(position)

    def position(self) -> int:
        if self._native_active and self.native_engine:
            return self.native_engine.position()
        return int(self.media_player.position())

    def set_volume(self, volume: int) -> None:
        self._volume = max(0, min(int(volume), 100))
        self.audio_output.setVolume(self._volume / 100)
        if self.native_engine:
            self.native_engine.set_volume(self._volume)

    def set_queue(self, tracks: list[str], current_index: int = -1) -> None:
        self._queue = [str(Path(path).expanduser().resolve()) for path in tracks]
        self._queue_index = (
            current_index if 0 <= current_index < len(self._queue) else -1
        )

        if self.native_engine:
            self.native_engine.queue_clear()
            self._native_queue_active = True

            for path in self._queue:
                if not self.native_engine.queue_add(path):
                    self._native_queue_active = False
                    break

            if self._queue_index >= 0 and self._native_queue_active:
                self._native_queue_active = self.native_engine.queue_set_current(
                    self._queue_index
                )

            self.native_engine.queue_set_shuffle(self._shuffle_enabled)
            self.native_engine.queue_set_repeat(False)

    def set_queue_index(self, index: int) -> None:
        if not 0 <= index < len(self._queue):
            return

        self._queue_index = index
        if self.native_engine and self._native_queue_active:
            if not self.native_engine.queue_set_current(index):
                self._native_queue_active = False

    def set_shuffle(self, enabled: bool) -> None:
        self._shuffle_enabled = bool(enabled)
        if self.native_engine and self._native_queue_active:
            self.native_engine.queue_set_shuffle(self._shuffle_enabled)

    def set_repeat_mode(self, mode: int) -> None:
        self._repeat_mode = max(0, min(int(mode), 2))
        self._repeat_enabled = self._repeat_mode != 0
        # The native API currently exposes one boolean that conflates repeat-one
        # and repeat-all. Keep it disabled and let this wrapper resolve the mode.
        if self.native_engine and self._native_queue_active:
            self.native_engine.queue_set_repeat(False)

    def set_repeat(self, enabled: bool) -> None:
        self.set_repeat_mode(1 if enabled else 0)

    def next_track(self, track_ended: bool = False) -> int:
        if not self._queue:
            return -1

        current = self._queue_index
        if current < 0:
            index = 0
        elif track_ended and self._repeat_mode == 1:
            index = current
        elif self._shuffle_enabled and len(self._queue) > 1:
            choices = [i for i in range(len(self._queue)) if i != current]
            index = random.choice(choices)
        elif current + 1 < len(self._queue):
            index = current + 1
        elif self._repeat_mode == 2:
            index = 0
        else:
            index = -1

        if index >= 0:
            self._queue_index = index
            if self.native_engine and self._native_queue_active:
                if not self.native_engine.queue_set_current(index):
                    self._native_queue_active = False
        return index

    def previous_track(self) -> int:
        if not self._queue:
            return -1

        index = (self._queue_index - 1) % len(self._queue)
        self._queue_index = index
        if self.native_engine and self._native_queue_active:
            if not self.native_engine.queue_set_current(index):
                self._native_queue_active = False
        return index

    def stop(self) -> None:
        if self.native_engine:
            self.native_engine.stop()
        self.media_player.stop()
        self._native_active = False
        self._native_state = 0

    def shutdown(self) -> None:
        self.native_timer.stop()
        if self.native_engine:
            self.native_engine.close()
            self.native_engine = None
        self.media_player.stop()

    def _poll_native_engine(self) -> None:
        if not self._native_active or not self.native_engine:
            return

        position = self.native_engine.position()
        duration = self.native_engine.duration()

        if duration != self._native_duration:
            self._native_duration = duration
            self.duration_changed.emit(duration)

        self.position_changed.emit(position)

        state = self.native_engine.state()
        previous_state = self._native_state
        if state != previous_state:
            self._native_state = state
            qt_states = {
                0: QMediaPlayer.PlaybackState.StoppedState,
                1: QMediaPlayer.PlaybackState.PlayingState,
                2: QMediaPlayer.PlaybackState.PausedState,
            }
            self.playback_state_changed.emit(qt_states[state])

            if previous_state == 1 and state == 0 and self.native_engine.at_end():
                self.track_ended.emit()

    def _handle_qt_position(self, position: int) -> None:
        if not self._native_active:
            self.position_changed.emit(int(position))

    def _handle_qt_duration(self, duration: int) -> None:
        if not self._native_active:
            self.duration_changed.emit(int(duration))

    def _handle_qt_playback_state(self, state) -> None:
        if not self._native_active:
            self.playback_state_changed.emit(state)

    def _handle_media_status(self, status) -> None:
        if (
            not self._native_active
            and status == QMediaPlayer.MediaStatus.EndOfMedia
        ):
            self.track_ended.emit()

    def _handle_error(self, _error, error_string: str) -> None:
        if not self._native_active and error_string:
            self.error_occurred.emit(error_string)
