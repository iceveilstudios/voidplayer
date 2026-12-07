from functools import lru_cache
from pathlib import Path

from PySide6.QtCore import Qt
from PySide6.QtGui import QColor, QImage, QPixmap
from mutagen import File


def _cover_bytes(audio) -> bytes | None:
    if audio is None:
        return None

    for picture in getattr(audio, "pictures", []):
        data = getattr(picture, "data", None)
        if isinstance(data, bytes) and data:
            return data

    tags = getattr(audio, "tags", None)
    if not tags:
        return None

    for value in tags.values():
        data = getattr(value, "data", None)
        if isinstance(data, bytes) and data:
            return data

        if isinstance(value, (list, tuple)):
            for item in value:
                if isinstance(item, bytes) and item:
                    return item

    return None


@lru_cache(maxsize=24)
def _load_track_artwork_cached(file_path: str, _modified_ns: int) -> tuple[QPixmap | None, QColor | None]:
    """Decode embedded cover art once per file version."""
    try:
        audio = File(Path(file_path).expanduser(), easy=False)
        data = _cover_bytes(audio)
        if not data:
            return None, None

        image = QImage.fromData(data)
        if image.isNull():
            return None, None

        if image.width() > 512 or image.height() > 512:
            image = image.scaled(
                512,
                512,
                Qt.AspectRatioMode.KeepAspectRatio,
                Qt.TransformationMode.SmoothTransformation,
            )
        pixmap = QPixmap.fromImage(image)
        sample = image.scaled(
            1,
            1,
            Qt.AspectRatioMode.IgnoreAspectRatio,
            Qt.TransformationMode.SmoothTransformation,
        )
        color = sample.pixelColor(0, 0).toHsv()

        # Keep the accent visible on a black interface.
        color.setHsv(
            color.hue() if color.hue() >= 0 else 0,
            max(90, color.saturation()),
            max(150, color.value()),
        )
        return pixmap, color
    except Exception:
        return None, None


def load_track_artwork(file_path: str) -> tuple[QPixmap | None, QColor | None]:
    path = Path(file_path).expanduser()
    try:
        modified_ns = path.stat().st_mtime_ns
    except OSError:
        return None, None
    return _load_track_artwork_cached(str(path.resolve()), modified_ns)


@lru_cache(maxsize=256)
def _load_track_metadata_cached(file_path: str, _modified_ns: int) -> tuple[str, str, str]:
    try:
        audio = File(Path(file_path), easy=True)
        if audio is None:
            return ("", "", "")
        tags = audio.tags or {}
        def first_tag(key: str) -> str:
            value = tags.get(key, "")
            if isinstance(value, (list, tuple)):
                value = value[0] if value else ""
            return str(value).strip() if value is not None else ""
        return (first_tag("title"), first_tag("artist"), first_tag("album"))
    except Exception:
        return ("", "", "")


def load_track_metadata(file_path: str) -> tuple[str, str, str]:
    path = Path(file_path).expanduser()
    try:
        modified_ns = path.stat().st_mtime_ns
    except OSError:
        return ("", "", "")
    return _load_track_metadata_cached(str(path.resolve()), modified_ns)
