import json
import os
import shutil
from pathlib import Path

from PySide6.QtCore import QStandardPaths


MAX_RECENT_TRACKS = 50
HISTORY_FILENAME = "recent_tracks.json"
SESSION_FILENAME = "session.json"


def _data_directory() -> Path:
    if os.name == "nt":
        base = Path(os.environ.get("APPDATA") or Path.home())
    else:
        base = Path(
            os.environ.get("XDG_DATA_HOME")
            or (Path.home() / ".local" / "share")
        )

    data_dir = base / "Iceveil Studios" / "VOID Player"
    data_dir.mkdir(parents=True, exist_ok=True)

    # Import previous sessions created by the Qt frontend before both
    # implementations shared this location.
    legacy_location = QStandardPaths.writableLocation(
        QStandardPaths.StandardLocation.AppDataLocation
    )
    if legacy_location:
        legacy_dir = Path(legacy_location)
        if legacy_dir != data_dir:
            for filename in (HISTORY_FILENAME, SESSION_FILENAME):
                source = legacy_dir / filename
                destination = data_dir / filename
                if source.is_file() and not destination.exists():
                    try:
                        shutil.copy2(source, destination)
                    except OSError:
                        pass

    return data_dir


def _history_file() -> Path:
    return _data_directory() / HISTORY_FILENAME


def _session_file() -> Path:
    return _data_directory() / SESSION_FILENAME


def _read_json(path: Path) -> dict:
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
        return data if isinstance(data, dict) else {}
    except (OSError, json.JSONDecodeError, TypeError):
        return {}


def _write_json(path: Path, payload: dict) -> None:
    temporary_file = path.with_suffix(".tmp")
    try:
        temporary_file.write_text(
            json.dumps(payload, ensure_ascii=False, indent=2),
            encoding="utf-8",
        )
        temporary_file.replace(path)
    except OSError:
        try:
            temporary_file.unlink(missing_ok=True)
        except OSError:
            pass


def _available_paths(items) -> list[str]:
    available = []
    seen = set()
    if not isinstance(items, list):
        return available

    for item in items:
        if not isinstance(item, str):
            continue
        path = Path(item).expanduser()
        if path.is_file():
            resolved = str(path.resolve())
            if resolved not in seen:
                seen.add(resolved)
                available.append(resolved)
    return available


def load_recent_tracks() -> list[str]:
    data = _read_json(_history_file())
    tracks = _available_paths(data.get("tracks", []))
    if tracks != data.get("tracks", []):
        _write_json(_history_file(), {"tracks": tracks[-MAX_RECENT_TRACKS:]})
    return tracks[-MAX_RECENT_TRACKS:]


def save_recent_tracks(new_tracks: list[str]) -> list[str]:
    recent_tracks = load_recent_tracks()
    for item in new_tracks:
        path = Path(item).expanduser()
        if not path.is_file():
            continue
        resolved = str(path.resolve())
        if resolved in recent_tracks:
            recent_tracks.remove(resolved)
        recent_tracks.append(resolved)

    recent_tracks = recent_tracks[-MAX_RECENT_TRACKS:]
    _write_json(_history_file(), {"tracks": recent_tracks})
    return recent_tracks


def load_session() -> dict:
    data = _read_json(_session_file())
    tracks = _available_paths(data.get("tracks", []))
    if not tracks:
        return {}

    current_path = data.get("current_path")
    try:
        old_index = int(data.get("current_index", 0))
    except (TypeError, ValueError):
        old_index = 0

    current_index = tracks.index(current_path) if current_path in tracks else old_index
    current_index = max(0, min(current_index, len(tracks) - 1))

    try:
        repeat_mode = int(data.get("repeat_mode", 1 if data.get("repeat") else 0))
    except (TypeError, ValueError):
        repeat_mode = 0

    return {
        "tracks": tracks,
        "current_index": current_index,
        "shuffle": bool(data.get("shuffle", False)),
        "repeat": bool(data.get("repeat", False)),
        "repeat_mode": max(0, min(repeat_mode, 2)),
    }


def save_session(
    tracks: list[str],
    current_index: int,
    shuffle: bool = False,
    repeat: bool = False,
    repeat_mode: int | None = None,
) -> None:
    current_path = (
        tracks[current_index]
        if 0 <= current_index < len(tracks)
        else None
    )
    valid_tracks = _available_paths(tracks)
    if not valid_tracks:
        return

    if current_path in valid_tracks:
        current_index = valid_tracks.index(current_path)
    else:
        current_index = max(0, min(int(current_index), len(valid_tracks) - 1))

    mode = max(0, min(int(repeat_mode), 2)) if repeat_mode is not None else (1 if repeat else 0)
    _write_json(
        _session_file(),
        {
            "tracks": valid_tracks,
            "current_index": current_index,
            "current_path": valid_tracks[current_index],
            "shuffle": bool(shuffle),
            "repeat": mode != 0,
            "repeat_mode": mode,
        },
    )


def clear_session() -> None:
    try:
        _session_file().unlink(missing_ok=True)
    except OSError:
        pass
