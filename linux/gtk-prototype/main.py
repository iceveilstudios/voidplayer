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
        lib.ve_queue_clear.argtypes = [ctypes.c_void_p]
        lib.ve_queue_clear.restype = None
        lib.ve_queue_add.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
        lib.ve_queue_add.restype = ctypes.c_int
        lib.ve_queue_remove.argtypes = [ctypes.c_void_p, ctypes.c_int]
        lib.ve_queue_remove.restype = ctypes.c_int
        lib.ve_queue_set_current.argtypes = [ctypes.c_void_p, ctypes.c_int]
        lib.ve_queue_set_current.restype = ctypes.c_int
        lib.ve_queue_get_current.argtypes = [ctypes.c_void_p]
        lib.ve_queue_get_current.restype = ctypes.c_int
        lib.ve_queue_next.argtypes = [ctypes.c_void_p, ctypes.c_int]
        lib.ve_queue_next.restype = ctypes.c_int
        lib.ve_queue_previous.argtypes = [ctypes.c_void_p]
        lib.ve_queue_previous.restype = ctypes.c_int
        lib.ve_queue_set_shuffle.argtypes = [ctypes.c_void_p, ctypes.c_int]
        lib.ve_queue_set_shuffle.restype = None
        lib.ve_queue_get_shuffle.argtypes = [ctypes.c_void_p]
        lib.ve_queue_get_shuffle.restype = ctypes.c_int
        lib.ve_queue_set_repeat.argtypes = [ctypes.c_void_p, ctypes.c_int]
        lib.ve_queue_set_repeat.restype = None
        lib.ve_queue_get_repeat.argtypes = [ctypes.c_void_p]
        lib.ve_queue_get_repeat.restype = ctypes.c_int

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

    def queue_clear(self) -> None:
        self.library.ve_queue_clear(self.handle)

    def queue_add(self, path: str) -> bool:
        return bool(self.library.ve_queue_add(self.handle, path.encode("utf-8")))
    def queue_remove(self, index: int) -> bool:
        return bool(self.library.ve_queue_remove(self.handle, index))

    def queue_set_current(self, index: int) -> bool:
        return bool(self.library.ve_queue_set_current(self.handle, index))

    def queue_current(self) -> int:
        return int(self.library.ve_queue_get_current(self.handle))

    def queue_next(self, track_ended: bool = False) -> int:
        return int(self.library.ve_queue_next(self.handle, int(track_ended)))

    def queue_previous(self) -> int:
        return int(self.library.ve_queue_previous(self.handle))

    def set_shuffle(self, enabled: bool) -> None:
        self.library.ve_queue_set_shuffle(self.handle, int(enabled))

    def shuffle(self) -> bool:
        return bool(self.library.ve_queue_get_shuffle(self.handle))

    def set_repeat(self, enabled: bool) -> None:
        self.library.ve_queue_set_repeat(self.handle, int(enabled))

    def repeat(self) -> bool:
        return bool(self.library.ve_queue_get_repeat(self.handle))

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
        self.queue: list[Path] = []
        self._updating_scale = False
        self._ended_handled = False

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
        top.set_margin_top(14)
        top.set_margin_start(22)
        top.set_margin_end(22)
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

        body = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=0)
        body.add_css_class("main-layout")
        body.set_hexpand(True)
        body.set_vexpand(True)
        root.append(body)

        # Left sidebar: search stays directly above the music queue.
        sidebar = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        sidebar.add_css_class("queue-sidebar")
        sidebar.set_size_request(270, -1)
        sidebar.set_margin_start(18)
        sidebar.set_margin_end(14)
        sidebar.set_margin_bottom(12)
        body.append(sidebar)

        queue_header = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        queue_header.add_css_class("queue-header")
        sidebar.append(queue_header)

        queue_heading = Gtk.Label(label="SUAS MÚSICAS")
        queue_heading.add_css_class("queue-heading")
        queue_heading.set_xalign(0)
        queue_heading.set_hexpand(True)
        queue_header.append(queue_heading)

        self.queue_label = Gtk.Label(label="0")
        self.queue_label.add_css_class("queue-count")
        queue_header.append(self.queue_label)

        self.queue_search = Gtk.SearchEntry()
        self.queue_search.add_css_class("queue-search")
        self.queue_search.set_placeholder_text("Pesquisar músicas...")
        self.queue_search.connect("search-changed", self._filter_queue)
        sidebar.append(self.queue_search)

        self.queue_list = Gtk.ListBox()
        self.queue_list.add_css_class("queue-list")
        self.queue_list.set_selection_mode(Gtk.SelectionMode.SINGLE)
        self.queue_list.connect("row-selected", self._on_queue_row_selected)

        self.queue_scroller = Gtk.ScrolledWindow()
        self.queue_scroller.add_css_class("queue-scroller")
        self.queue_scroller.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        self.queue_scroller.set_vexpand(True)
        self.queue_scroller.set_child(self.queue_list)
        sidebar.append(self.queue_scroller)

        queue_actions = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=7)
        queue_actions.add_css_class("queue-actions")
        sidebar.append(queue_actions)

        add_button = self._icon_button("list-add-symbolic", "Adicionar músicas")
        add_button.add_css_class("sidebar-icon-button")
        add_button.set_hexpand(True)
        add_button.connect("clicked", self._open_file)
        queue_actions.append(add_button)

        remove_button = self._icon_button("list-remove-symbolic", "Remover música selecionada")
        remove_button.add_css_class("sidebar-icon-button")
        remove_button.connect("clicked", self._remove_selected_track)
        queue_actions.append(remove_button)

        clear_button = self._icon_button("edit-clear-all-symbolic", "Limpar fila")
        clear_button.add_css_class("sidebar-icon-button")
        clear_button.connect("clicked", self._clear_queue)
        queue_actions.append(clear_button)

        separator = Gtk.Separator(orientation=Gtk.Orientation.VERTICAL)
        separator.add_css_class("layout-separator")
        body.append(separator)

        # Right side: focused playback area with compact transport controls.
        player_area = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12)
        player_area.add_css_class("player-area")
        player_area.set_hexpand(True)
        player_area.set_vexpand(True)
        player_area.set_margin_start(30)
        player_area.set_margin_end(30)
        player_area.set_margin_top(18)
        player_area.set_margin_bottom(8)
        body.append(player_area)

        player_center = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        player_center.add_css_class("player-center")
        player_center.set_halign(Gtk.Align.CENTER)
        player_center.set_valign(Gtk.Align.CENTER)
        player_center.set_hexpand(True)
        player_center.set_vexpand(True)
        player_area.append(player_center)

        cover = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        cover.add_css_class("cover")
        cover.set_size_request(220, 220)
        cover.set_halign(Gtk.Align.CENTER)
        cover.set_valign(Gtk.Align.CENTER)
        cover.set_hexpand(False)
        cover.set_vexpand(False)
        cover_label = Gtk.Label(label="V")
        cover_label.add_css_class("cover-mark")
        cover.append(cover_label)
        player_center.append(cover)

        self.track_title = Gtk.Label(label="Nenhuma música selecionada")
        self.track_title.add_css_class("track-title")
        self.track_title.set_ellipsize(3)
        self.track_title.set_max_width_chars(42)
        self.track_title.set_margin_top(5)
        player_center.append(self.track_title)

        self.track_subtitle = Gtk.Label(label="Escolha uma música na sua biblioteca")
        self.track_subtitle.add_css_class("track-subtitle")
        player_center.append(self.track_subtitle)

        progress_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=4)
        progress_box.add_css_class("progress-box")
        progress_box.set_margin_top(8)
        progress_box.set_hexpand(True)
        player_center.append(progress_box)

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

        controls = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=9)
        controls.add_css_class("transport")
        controls.set_halign(Gtk.Align.CENTER)
        player_center.append(controls)

        self.shuffle_button = self._icon_button("media-playlist-shuffle-symbolic", "Aleatório")
        self.shuffle_button.connect("clicked", self._toggle_shuffle)
        self.shuffle_button.set_sensitive(False)
        controls.append(self.shuffle_button)

        self.previous_button = self._icon_button("media-skip-backward-symbolic", "Faixa anterior")
        self.previous_button.connect("clicked", self._previous_track)
        self.previous_button.set_sensitive(False)
        controls.append(self.previous_button)

        self.play_button = Gtk.Button()
        self.play_button.set_icon_name("media-playback-start-symbolic")
        self.play_button.add_css_class("play-button")
        self.play_button.set_tooltip_text("Reproduzir")
        self.play_button.set_sensitive(False)
        self.play_button.connect("clicked", self._toggle_playback)
        controls.append(self.play_button)

        self.next_button = self._icon_button("media-skip-forward-symbolic", "Próxima faixa")
        self.next_button.connect("clicked", self._next_track)
        self.next_button.set_sensitive(False)
        controls.append(self.next_button)

        self.repeat_button = self._icon_button("media-playlist-repeat-symbolic", "Repetir faixa")
        self.repeat_button.connect("clicked", self._toggle_repeat)
        self.repeat_button.set_sensitive(False)
        controls.append(self.repeat_button)

        self.stop_button = self._icon_button("media-playback-stop-symbolic", "Parar")
        self.stop_button.set_sensitive(False)
        self.stop_button.connect("clicked", self._stop_playback)
        controls.append(self.stop_button)

        volume_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=9)
        volume_row.add_css_class("volume-row")
        volume_row.set_halign(Gtk.Align.CENTER)
        volume_row.set_margin_top(4)
        player_center.append(volume_row)

        volume_icon = Gtk.Image.new_from_icon_name("audio-volume-high-symbolic")
        volume_icon.add_css_class("muted-icon")
        volume_row.append(volume_icon)
        self.volume = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, 0, 100, 1)
        self.volume.set_value(70)
        self.volume.set_size_request(130, -1)
        self.volume.set_draw_value(False)
        self.volume.connect("value-changed", self._on_volume_changed)
        volume_row.append(self.volume)

        self.status = Gtk.Label(label=self.engine_error or "Pronto para reproduzir")
        self.status.add_css_class("status")
        self.status.set_wrap(True)
        self.status.set_justify(Gtk.Justification.CENTER)
        root.append(self.status)

        self._queue_ui_state = None
        self._updating_queue_list = False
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
        # Gtk.FileChooserNative has triggered GTK_IS_FILE_SYSTEM_MODEL
        # criticals and a native segfault on some Mint/GTK installations.
        # Gtk.FileDialog uses GTK's newer asynchronous chooser API.
        dialog = Gtk.FileDialog.new()
        dialog.set_title("Adicionar músicas")
        dialog.set_modal(True)
        dialog.open_multiple(self, None, self._on_files_chosen)

    def _on_files_chosen(
        self, dialog: Gtk.FileDialog, result: Gio.AsyncResult
    ) -> None:
        try:
            files = dialog.open_multiple_finish(result)
        except GLib.Error as exc:
            # Cancellation is normal; report other chooser errors without
            # terminating the player.
            if getattr(exc, "code", None) is not None:
                self.status.set_text(f"Não foi possível abrir o seletor: {exc.message}")
            return

        added = 0
        for index in range(files.get_n_items()):
            file = files.get_item(index)
            raw_path = file.get_path() if file else None
            path = Path(raw_path) if raw_path else None
            if path and path.is_file() and path.suffix.lower() in AUDIO_EXTENSIONS:
                if path not in self.queue and self.engine and self.engine.queue_add(str(path)):
                    self.queue.append(path)
                    added += 1

        if added:
            self._update_queue_ui()
            if self.current_file is None:
                self._play_queue_index(0)
            else:
                self.status.set_text(f"{added} música(s) adicionada(s) à fila")
        elif files.get_n_items() > 0:
            self.status.set_text("Nenhum arquivo de áudio compatível foi adicionado.")

    def _update_queue_ui(self) -> None:
        total = len(self.queue)
        current = self.engine.queue_current() if self.engine else -1
        self.queue_label.set_text(f"{total} faixa(s)")
        state = (tuple(str(path) for path in self.queue), current)

        if state != self._queue_ui_state:
            self._updating_queue_list = True
            child = self.queue_list.get_first_child()
            while child:
                next_child = child.get_next_sibling()
                self.queue_list.remove(child)
                child = next_child

            for index, path in enumerate(self.queue):
                row = Gtk.ListBoxRow()
                row.set_activatable(True)
                row.set_selectable(True)
                row_label = Gtk.Label(label=path.stem)
                row_label.add_css_class("queue-track-label")
                row_label.set_xalign(0)
                row_label.set_ellipsize(3)
                row_label.set_max_width_chars(64)
                row_label.set_margin_start(12)
                row_label.set_margin_end(12)
                row_label.set_margin_top(8)
                row_label.set_margin_bottom(8)
                row.set_child(row_label)
                if index == current:
                    row.add_css_class("current-track")
                self.queue_list.append(row)

            selected = self.queue_list.get_row_at_index(current) if 0 <= current < total else None
            self.queue_list.select_row(selected)
            self._queue_ui_state = state
            self._updating_queue_list = False
            # Keep the active search applied after queue mutations/rebuilds.
            self._filter_queue(self.queue_search)

        has_queue = total > 0
        for button in (self.previous_button, self.next_button, self.shuffle_button, self.repeat_button):
            button.set_sensitive(has_queue)

    def _filter_queue(self, entry: Gtk.SearchEntry) -> None:
        query = entry.get_text().strip().casefold()
        row = self.queue_list.get_first_child()
        while row:
            label = row.get_child()
            text = label.get_text() if isinstance(label, Gtk.Label) else ""
            row.set_visible(not query or query in text.casefold())
            row = row.get_next_sibling()

    def _remove_selected_track(self, _button: Gtk.Button) -> None:
        row = self.queue_list.get_selected_row()
        if row is None or not self.engine:
            self.status.set_text("Selecione uma música para remover.")
            return
        index = row.get_index()
        was_current = index == self.engine.queue_current()
        if was_current:
            self.engine.stop()
            self.current_file = None
            self.track_title.set_text("Nenhuma música selecionada")
            self.track_subtitle.set_text("Escolha uma faixa da fila para reproduzir")
            self.play_button.set_sensitive(False)
            self.stop_button.set_sensitive(False)
        if self.engine.queue_remove(index):
            del self.queue[index]
            self._queue_ui_state = None
            self._update_queue_ui()
            self.status.set_text("Música removida da fila")
        else:
            self.status.set_text("Não foi possível remover essa música.")

    def _clear_queue(self, _button: Gtk.Button) -> None:
        if not self.engine:
            return
        self.engine.stop()
        self.engine.queue_clear()
        self.queue.clear()
        self.current_file = None
        self.track_title.set_text("Nenhuma música selecionada")
        self.track_subtitle.set_text("Abra arquivos para começar")
        self.play_button.set_sensitive(False)
        self.stop_button.set_sensitive(False)
        self._queue_ui_state = None
        self._update_queue_ui()
        self.status.set_text("Fila limpa")

    def _on_queue_row_selected(self, _listbox: Gtk.ListBox, row: Gtk.ListBoxRow | None) -> None:
        if self._updating_queue_list or row is None:
            return
        index = row.get_index()
        if index >= 0 and self.engine and index != self.engine.queue_current():
            self._play_queue_index(index)

    def _play_queue_index(self, index: int) -> None:
        if not self.engine or not 0 <= index < len(self.queue):
            return
        if not self.engine.queue_set_current(index):
            self.status.set_text("Não foi possível selecionar essa faixa na fila.")
            return
        self._load_track(self.queue[index], add_to_queue=False)

    def _load_track(self, path: Path, add_to_queue: bool = True) -> None:
        if not self.engine:
            self.status.set_text(self.engine_error)
            return
        if add_to_queue and path not in self.queue:
            if not self.engine.queue_add(str(path)):
                self.status.set_text("Não foi possível adicionar a música à fila.")
                return
            self.queue.append(path)
            self.engine.queue_set_current(len(self.queue) - 1)
            self._update_queue_ui()
        if not self.engine.load(str(path)):
            self.status.set_text(self.engine.error())
            return
        self._ended_handled = False
        self.current_file = path
        self.track_title.set_text(path.stem)
        self.track_subtitle.set_text("Arquivo local  •  VOID Engine")
        self.play_button.set_sensitive(True)
        self.stop_button.set_sensitive(True)
        self._update_queue_ui()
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

    def _next_track(self, _button: Gtk.Button | None = None) -> None:
        if not self.engine:
            return
        index = self.engine.queue_next(False)
        if index >= 0:
            self._play_queue_index(index)
        else:
            self.status.set_text("Fim da fila")

    def _previous_track(self, _button: Gtk.Button) -> None:
        if not self.engine:
            return
        index = self.engine.queue_previous()
        if index >= 0:
            self._play_queue_index(index)

    def _toggle_shuffle(self, _button: Gtk.Button) -> None:
        if not self.engine:
            return
        enabled = not self.engine.shuffle()
        self.engine.set_shuffle(enabled)
        self.shuffle_button.set_opacity(1.0 if enabled else 0.65)
        self.shuffle_button.set_tooltip_text("Aleatório: ligado" if enabled else "Aleatório: desligado")
        self.status.set_text("Modo aleatório ativado" if enabled else "Modo aleatório desativado")

    def _toggle_repeat(self, _button: Gtk.Button) -> None:
        if not self.engine:
            return
        enabled = not self.engine.repeat()
        self.engine.set_repeat(enabled)
        self.repeat_button.set_opacity(1.0 if enabled else 0.65)
        self.repeat_button.set_tooltip_text("Repetição: ligada" if enabled else "Repetição: desligada")
        self.status.set_text("Repetição ativada" if enabled else "Repetição desativada")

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
        if self.engine.at_end() and not self._ended_handled:
            self._ended_handled = True
            index = self.engine.queue_next(True)
            if index >= 0:
                self._play_queue_index(index)
            else:
                self.status.set_text("Fim da fila")
        self._update_queue_ui()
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
