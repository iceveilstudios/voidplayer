import ctypes
import os
import sys
from pathlib import Path


class NativeAudioEngine:
    """Small ctypes bridge for the native VOID Engine library."""

    def __init__(self, library_path: Path):
        # The exported C API uses the default cdecl calling convention.
        loader = ctypes.CDLL
        self._library = loader(str(library_path))

        self._library.ve_create.restype = ctypes.c_void_p
        self._library.ve_destroy.argtypes = [ctypes.c_void_p]
        self._library.ve_destroy.restype = None

        self._library.ve_load.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
        self._library.ve_load.restype = ctypes.c_int

        self._library.ve_play.argtypes = [ctypes.c_void_p]
        self._library.ve_play.restype = ctypes.c_int
        self._library.ve_pause.argtypes = [ctypes.c_void_p]
        self._library.ve_pause.restype = None
        self._library.ve_stop.argtypes = [ctypes.c_void_p]
        self._library.ve_stop.restype = None

        self._library.ve_set_position_ms.argtypes = [
            ctypes.c_void_p,
            ctypes.c_uint64,
        ]
        self._library.ve_set_position_ms.restype = None
        self._library.ve_get_position_ms.argtypes = [ctypes.c_void_p]
        self._library.ve_get_position_ms.restype = ctypes.c_uint64
        self._library.ve_get_duration_ms.argtypes = [ctypes.c_void_p]
        self._library.ve_get_duration_ms.restype = ctypes.c_uint64

        self._library.ve_set_volume.argtypes = [ctypes.c_void_p, ctypes.c_float]
        self._library.ve_set_volume.restype = None
        self._library.ve_get_state.argtypes = [ctypes.c_void_p]
        self._library.ve_get_state.restype = ctypes.c_int
        self._library.ve_is_at_end.argtypes = [ctypes.c_void_p]
        self._library.ve_is_at_end.restype = ctypes.c_int
        self._library.ve_get_last_error.argtypes = [ctypes.c_void_p]
        self._library.ve_get_last_error.restype = ctypes.c_char_p

        self._library.ve_queue_clear.argtypes = [ctypes.c_void_p]
        self._library.ve_queue_clear.restype = None
        self._library.ve_queue_add.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
        self._library.ve_queue_add.restype = ctypes.c_int
        self._library.ve_queue_set_current.argtypes = [ctypes.c_void_p, ctypes.c_int]
        self._library.ve_queue_set_current.restype = ctypes.c_int
        self._library.ve_queue_get_current.argtypes = [ctypes.c_void_p]
        self._library.ve_queue_get_current.restype = ctypes.c_int
        self._library.ve_queue_next.argtypes = [ctypes.c_void_p, ctypes.c_int]
        self._library.ve_queue_next.restype = ctypes.c_int
        self._library.ve_queue_previous.argtypes = [ctypes.c_void_p]
        self._library.ve_queue_previous.restype = ctypes.c_int
        self._library.ve_queue_set_shuffle.argtypes = [ctypes.c_void_p, ctypes.c_int]
        self._library.ve_queue_set_shuffle.restype = None
        self._library.ve_queue_get_shuffle.argtypes = [ctypes.c_void_p]
        self._library.ve_queue_get_shuffle.restype = ctypes.c_int
        self._library.ve_queue_set_repeat.argtypes = [ctypes.c_void_p, ctypes.c_int]
        self._library.ve_queue_set_repeat.restype = None
        self._library.ve_queue_get_repeat.argtypes = [ctypes.c_void_p]
        self._library.ve_queue_get_repeat.restype = ctypes.c_int

        self._handle = self._library.ve_create()
        if not self._handle:
            raise RuntimeError("O VOID Engine não conseguiu iniciar o dispositivo de áudio.")

    @staticmethod
    def _find_library() -> Path | None:
        root = Path(__file__).resolve().parent
        project = root.parent

        names = (
            ("void_engine.dll",)
            if os.name == "nt"
            else ("libvoid_engine.so", "void_engine.so")
            if sys.platform.startswith("linux")
            else ("libvoid_engine.dylib",)
        )

        candidates = []
        configured = os.environ.get("VOID_ENGINE_LIBRARY")
        if configured:
            candidates.append(Path(configured).expanduser())

        for name in names:
            candidates.extend(
                (
                    root / "native" / name,
                    root.parent / "native" / name,
                    project / "build" / "native-engine" / "native" / "Release" / name,
                    project / "build" / "native-engine" / "native" / name,
                    project / "native-build" / "native" / "Release" / name,
                    project / "native-build" / "native" / name,
                    project / "build" / "native" / "Release" / name,
                )
            )

        for candidate in candidates:
            if candidate.is_file():
                return candidate.resolve()

        return None

    @classmethod
    def create(cls):
        library_path = cls._find_library()
        if library_path is None:
            return None

        try:
            return cls(library_path)
        except (AttributeError, OSError, RuntimeError):
            return None

    @property
    def last_error(self) -> str:
        raw = self._library.ve_get_last_error(self._handle)
        return raw.decode("utf-8", errors="replace") if raw else "Erro desconhecido."

    def load(self, file_path: str) -> bool:
        encoded_path = str(Path(file_path).resolve()).encode("utf-8")
        return bool(self._library.ve_load(self._handle, encoded_path))

    def play(self) -> bool:
        return bool(self._library.ve_play(self._handle))

    def pause(self) -> None:
        self._library.ve_pause(self._handle)

    def stop(self) -> None:
        self._library.ve_stop(self._handle)

    def set_position(self, position_ms: int) -> None:
        self._library.ve_set_position_ms(
            self._handle,
            max(0, int(position_ms)),
        )

    def position(self) -> int:
        return int(self._library.ve_get_position_ms(self._handle))

    def duration(self) -> int:
        return int(self._library.ve_get_duration_ms(self._handle))

    def set_volume(self, volume: int) -> None:
        value = max(0, min(int(volume), 100)) / 100.0
        self._library.ve_set_volume(self._handle, value)

    def state(self) -> int:
        return int(self._library.ve_get_state(self._handle))

    def at_end(self) -> bool:
        return bool(self._library.ve_is_at_end(self._handle))

    def queue_clear(self) -> None:
        self._library.ve_queue_clear(self._handle)

    def queue_add(self, file_path: str) -> bool:
        encoded_path = str(Path(file_path).resolve()).encode("utf-8")
        return bool(self._library.ve_queue_add(self._handle, encoded_path))

    def queue_set_current(self, index: int) -> bool:
        return bool(self._library.ve_queue_set_current(self._handle, int(index)))

    def queue_current(self) -> int:
        return int(self._library.ve_queue_get_current(self._handle))

    def queue_next(self, track_ended: bool = False) -> int:
        return int(self._library.ve_queue_next(self._handle, int(track_ended)))

    def queue_previous(self) -> int:
        return int(self._library.ve_queue_previous(self._handle))

    def queue_set_shuffle(self, enabled: bool) -> None:
        self._library.ve_queue_set_shuffle(self._handle, int(bool(enabled)))

    def queue_shuffle(self) -> bool:
        return bool(self._library.ve_queue_get_shuffle(self._handle))

    def queue_set_repeat(self, enabled: bool) -> None:
        self._library.ve_queue_set_repeat(self._handle, int(bool(enabled)))

    def queue_repeat(self) -> bool:
        return bool(self._library.ve_queue_get_repeat(self._handle))

    def close(self) -> None:
        if self._handle:
            self._library.ve_destroy(self._handle)
            self._handle = None
