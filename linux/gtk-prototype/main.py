#!/usr/bin/env python3
"""Isolated GTK4 prototype for VOID PLAYER (Linux only).

Run with the system Python that provides PyGObject:
    /usr/bin/python3 linux/gtk-prototype/main.py
"""
from __future__ import annotations

import ctypes
import os
import sys
from pathlib import Path

import gi

gi.require_version("Gtk", "4.0")
from gi.repository import Gdk, Gio, GLib, Gtk


ROOT = Path(__file__).resolve().parents[2]
AUDIO_EXTENSIONS = {
    ".mp3", ".wav", ".flac", ".ogg", ".m4a", ".aac", ".opus", ".wma"
}


def find_engine() -> Path | None:
    configured = os.environ.get("VOID_ENGINE_LIBRARY")
    candidates = [Path(configured).expanduser()] if configured else []
    candidates.extend(
        [
            ROOT / "build/native-engine/native/Release/libvoid_engine.so",
            ROOT / "build/native-engine/native/libvoid_engine.so",
            ROOT / "native-build/native/Release/libvoid_engine.so",
            ROOT / "void_player/native/libvoid_engine.so",
        ]
    )
    return next((path.resolve() for path in candidates if path.is_file()), None)


class VoidEngine:
    """Small Linux ctypes wrapper around the existing C playback engine."""

    def __init__(self, library_path: Path):
        self.library = ctypes.CDLL(str(library_path))
        lib = self.library
        lib.ve_create.argtypes = []
        lib.ve_create.restype = ctypes.c_void_p
        lib.ve_destroy.argtypes = [ctypes.c_void_p]
        lib.ve_destroy.restype = None
        lib.ve_load.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
        lib.ve_load.restype = ctypes.c_int
        lib.ve_play.argtypes = [ctypes.c_void_p]
        lib.ve_play.restype = ctypes.c_int
        lib.ve_pause.argtypes = [ctypes.c_void_p]
        lib.ve_pause.restype = None
        lib.ve_stop.argtypes = [ctypes.c_void_p]
        lib.ve_stop.restype = None
        lib.ve_set_position_ms.argtypes = [ctypes.c_void_p, ctypes.c_uint64]
        lib.ve_set_position_ms.restype = None
        lib.ve_get_position_ms.argtypes = [ctypes.c_void_p]
        lib.ve_get_position_ms.restype = ctypes.c_uint64
        lib.ve_get_duration_ms.argtypes = [ctypes.c_void_p]
        lib.ve_get_duration_ms.restype = ctypes.c_uint64
        lib.ve_set_volume.argtypes = [ctypes.c_void_p, ctypes.c_float]
        lib.ve_set_volume.restype = None
        lib.ve_get_state.argtypes = [ctypes.c_void_p]
        lib.ve_get_state.restype = ctypes.c_int
        lib.ve_is_at_end.argtypes = [ctypes.c_void_p]
        lib.ve_is_at_end.restype = ctypes.c_int
        lib.ve_get_last_error.argtypes = [ctypes.c_void_p]
        lib.ve_get_last_error.restype = ctypes.c_char_p

        self.handle = lib.ve_create()
        if not self.handle:
            raise RuntimeError("O VOID Engine não conseguiu iniciar o dispositivo de áudio.")

    def load(self, path: str) -> bool:
        return bool(self.library.ve_load(self.handle, path.encode("utf-8")))

    def play(self) -> bool:
        return bool(self.library.ve_play(self.handle))

    def pause(self) -> None:
        self.library.ve_pause(self.handle)

    def stop(self) -> None:
        self.library.ve_stop(self.handle)

    def position(self) -> int:
        return int(self.library.ve_get_position_ms(self.handle))

    def duration(self) -> int:
        return int(self.library.ve_get_duration_ms(self.handle))

    def state(self) -> int:
        return int(self.library.ve_get_state(self.handle))

    def at_end(self) -> bool:
        return bool(self.library.ve_is_at_end(self.handle))

    def set_position(self, value: int) -> None:
        self.library.ve_set_position_ms(self.handle, max(0, int(value)))

    def set_volume(self, value: float) -> None:
        self.library.ve_set_volume(self.handle, max(0.0, min(1.0, value)))

    def error(self) -> str:
        raw = self.library.ve_get_last_error(self.handle)
        return raw.decode("utf-8", errors="replace") if raw else "Erro desconhecido."

    def close(self) -> None:
        if self.handle:
            self.library.ve_destroy(self.handle)
            self.handle = None


def format_time(milliseconds: int) -> str:
    seconds = max(0, milliseconds // 1000)
    return f"{seconds // 60:02d}:{seconds % 60:02d}"


class VoidWindow(Gtk.ApplicationWindow):
    def __init__(self, app: Gtk.Application):
        super().__init__(application=app, title="VOID PLAYER")
        self.set_default_size(920, 680)
        self.set_size_request(560, 480)

        self.engine: VoidEngine | None = None
        self.current_file: Path | None = None
        self._updating_scale = False
        self._was_playing = False

        engine_path = find_engine()
        if engine_path:
            try:
                self.engine = VoidEngine(engine_path)
            except (OSError, AttributeError, RuntimeError) as exc:
                self.engine_error = str(exc)
            else:
                self.engine_error = ""
        else:
            self.engine_error = "VOID Engine não encontrado. Compile a biblioteca C antes de testar áudio."

        self._build_ui()
        self._load_css()
        self.connect("close-request", self._on_close)
        GLib.timeout_add(150, self._refresh_playback)

    def _build_ui(self) -> None:
        root = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=0)
        root.add_css_class("app-shell")
        self.set_child(root)

        top = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=12)
        top.add_css_class("topbar")
        top.set_margin_top(18)
        top.set_margin_start(24)
        top.set_margin_end(24)
        top.set_margin_bottom(12)
        root.append(top)

        brand = Gtk.Label(label="VOID")
        brand.add_css_class("brand")
        top.append(brand)

        edition = Gtk.Label(label="PLAYER  /  LINUX PREVIEW")
        edition.add_css_class("eyebrow")
        edition.set_hexpand(True)
        edition.set_xalign(0)
        top.append(edition)

        open_button = Gtk.Button(label="Abrir música")
        open_button.add_css_class("open-button")
        open_button.connect("clicked", self._open_file)
        top.append(open_button)

        content = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=18)
        content.add_css_class("content")
        content.set_halign(Gtk.Align.CENTER)
        content.set_valign(Gtk.Align.CENTER)
        content.set_hexpand(True)
        content.set_vexpand(True)
        content.set_margin_start(28)
        content.set_margin_end(28)
        content.set_margin_top(16)
        content.set_margin_bottom(20)
        root.append(content)

        cover = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        cover.add_css_class("cover")
        cover.set_size_request(250, 250)
        cover.set_halign(Gtk.Align.CENTER)
        cover.set_valign(Gtk.Align.CENTER)
        cover.set_hexpand(False)
        cover.set_vexpand(False)
        cover_label = Gtk.Label(label="V")
        cover_label.add_css_class("cover-mark")
        cover.append(cover_label)
        content.append(cover)

        self.track_title = Gtk.Label(label="Nenhuma música selecionada")
        self.track_title.add_css_class("track-title")
        self.track_title.set_ellipsize(3)
        self.track_title.set_max_width_chars(42)
        content.append(self.track_title)

        self.track_subtitle = Gtk.Label(label="Abra um arquivo para começar")
        self.track_subtitle.add_css_class("track-subtitle")
        content.append(self.track_subtitle)

        progress_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=5)
        progress_box.set_margin_top(6)
        content.append(progress_box)

        self.progress = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, 0, 100, 1)
        self.progress.add_css_class("progress")
        self.progress.set_draw_value(False)
        self.progress.set_hexpand(True)
        self.progress.connect("value-changed", self._on_progress_changed)
        progress_box.append(self.progress)

        times = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL)
        self.elapsed = Gtk.Label(label="00:00")
        self.elapsed.add_css_class("time-label")
        self.remaining = Gtk.Label(label="00:00")
        self.remaining.add_css_class("time-label")
        self.remaining.set_hexpand(True)
        self.remaining.set_xalign(1)
        times.append(self.elapsed)
        times.append(self.remaining)
        progress_box.append(times)

        controls = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=14)
        controls.add_css_class("transport")
        controls.set_halign(Gtk.Align.CENTER)
        content.append(controls)

        self.previous_button = self._icon_button("media-skip-backward-symbolic", "Faixa anterior")
        self.previous_button.set_sensitive(False)
        controls.append(self.previous_button)

        self.play_button = Gtk.Button()
        self.play_button.set_icon_name("media-playback-start-symbolic")
        self.play_button.add_css_class("play-button")
        self.play_button.set_tooltip_text("Reproduzir")
        self.play_button.set_sensitive(False)
        self.play_button.connect("clicked", self._toggle_playback)
        controls.append(self.play_button)

        self.stop_button = self._icon_button("media-playback-stop-symbolic", "Parar")
        self.stop_button.set_sensitive(False)
        self.stop_button.connect("clicked", self._stop_playback)
        controls.append(self.stop_button)

        volume_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=10)
        volume_row.set_halign(Gtk.Align.CENTER)
        volume_row.set_margin_top(4)
        content.append(volume_row)

        volume_icon = Gtk.Image.new_from_icon_name("audio-volume-high-symbolic")
        volume_icon.add_css_class("muted-icon")
        volume_row.append(volume_icon)
        self.volume = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, 0, 100, 1)
        self.volume.set_value(70)
        self.volume.set_size_request(150, -1)
        self.volume.set_draw_value(False)
        self.volume.connect("value-changed", self._on_volume_changed)
        volume_row.append(self.volume)

        self.status = Gtk.Label(label=self.engine_error or "Pronto para reproduzir")
        self.status.add_css_class("status")
        self.status.set_wrap(True)
        self.status.set_justify(Gtk.Justification.CENTER)
        root.append(self.status)

        if self.engine:
            self.engine.set_volume(0.70)

    def _icon_button(self, icon_name: str, tooltip: str) -> Gtk.Button:
        button = Gtk.Button()
        button.set_icon_name(icon_name)
        button.add_css_class("transport-button")
        button.set_tooltip_text(tooltip)
        return button

    def _load_css(self) -> None:
        css_path = Path(__file__).with_name("style.css")
        provider = Gtk.CssProvider()
        try:
            provider.load_from_path(str(css_path))
            display = Gdk.Display.get_default()
            if display:
                Gtk.StyleContext.add_provider_for_display(
                    display, provider, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION
                )
        except GLib.Error as exc:
            self.status.set_text(f"Não foi possível carregar o tema: {exc.message}")

    def _open_file(self, _button: Gtk.Button) -> None:
        chooser = Gtk.FileChooserNative.new(
            "Abrir música", self, Gtk.FileChooserAction.OPEN, "Abrir", "Cancelar"
        )
        audio_filter = Gtk.FileFilter()
        audio_filter.set_name("Arquivos de áudio")
        for extension in sorted(AUDIO_EXTENSIONS):
            audio_filter.add_pattern(f"*{extension}")
            audio_filter.add_pattern(f"*{extension.upper()}")
        chooser.add_filter(audio_filter)
        chooser.connect("response", self._on_file_chosen)
        chooser.show()

    def _on_file_chosen(self, chooser: Gtk.FileChooserNative, response: int) -> None:
        if response == Gtk.ResponseType.ACCEPT:
            file = chooser.get_file()
            path = Path(file.get_path()) if file and file.get_path() else None
            if path and path.is_file():
                self._load_track(path)
        chooser.destroy()

    def _load_track(self, path: Path) -> None:
        if not self.engine:
            self.status.set_text(self.engine_error)
            return
        if not self.engine.load(str(path)):
            self.status.set_text(self.engine.error())
            return
        self.current_file = path
        self.track_title.set_text(path.stem)
        self.track_subtitle.set_text("Arquivo local  •  VOID Engine")
        self.play_button.set_sensitive(True)
        self.stop_button.set_sensitive(True)
        self.previous_button.set_sensitive(False)
        self.engine.set_volume(self.volume.get_value() / 100.0)
        if self.engine.play():
            self.status.set_text("Reproduzindo")
            self._update_play_icon()
        else:
            self.status.set_text(self.engine.error())

    def _toggle_playback(self, _button: Gtk.Button) -> None:
        if not self.engine or not self.current_file:
            return
        if self.engine.state() == 1:
            self.engine.pause()
            self.status.set_text("Pausado")
        elif self.engine.play():
            self.status.set_text("Reproduzindo")
        else:
            self.status.set_text(self.engine.error())
        self._update_play_icon()

    def _stop_playback(self, _button: Gtk.Button) -> None:
        if self.engine:
            self.engine.stop()
            self.status.set_text("Parado")
            self._update_play_icon()
            self._refresh_playback()

    def _on_progress_changed(self, scale: Gtk.Scale) -> None:
        # Gtk.Scale emits value-changed while the user drags or clicks the
        # slider. Playback refreshes set _updating_scale to avoid seeking
        # back to the position currently reported by the engine.
        if self._updating_scale:
            return
        if self.engine and self.current_file:
            self.engine.set_position(int(scale.get_value()))

    def _on_volume_changed(self, scale: Gtk.Scale) -> None:
        if self.engine:
            self.engine.set_volume(scale.get_value() / 100.0)

    def _refresh_playback(self) -> bool:
        if not self.engine or not self.current_file:
            return GLib.SOURCE_CONTINUE
        duration = self.engine.duration()
        position = self.engine.position()
        self._updating_scale = True
        self.progress.set_range(0, max(1, duration))
        self.progress.set_value(min(position, duration) if duration else 0)
        self._updating_scale = False
        self.elapsed.set_text(format_time(position))
        self.remaining.set_text(format_time(duration))
        self._update_play_icon()
        if self.engine.at_end():
            self.status.set_text("Faixa concluída")
        return GLib.SOURCE_CONTINUE

    def _update_play_icon(self) -> None:
        if self.engine and self.engine.state() == 1:
            self.play_button.set_icon_name("media-playback-pause-symbolic")
            self.play_button.set_tooltip_text("Pausar")
        else:
            self.play_button.set_icon_name("media-playback-start-symbolic")
            self.play_button.set_tooltip_text("Reproduzir")

    def _on_close(self, _window: Gtk.Window) -> bool:
        if self.engine:
            self.engine.close()
            self.engine = None
        return False


class VoidApplication(Gtk.Application):
    def __init__(self):
        super().__init__(application_id="studio.iceveil.VoidPlayer.GtkPreview",
                         flags=Gio.ApplicationFlags.DEFAULT_FLAGS)

    def do_activate(self) -> None:
        window = self.props.active_window
        if not window:
            window = VoidWindow(self)
        window.present()


def main() -> int:
    app = VoidApplication()
    return app.run(sys.argv)


if __name__ == "__main__":
    raise SystemExit(main())
