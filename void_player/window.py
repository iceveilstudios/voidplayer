from pathlib import Path

from PySide6.QtCore import Qt, QSize, QSettings
from PySide6.QtGui import QColor, QFont, QFontDatabase, QIcon, QPixmap
from PySide6.QtWidgets import (
    QFileDialog,
    QGraphicsDropShadowEffect,
    QHBoxLayout,
    QLabel,
    QListWidget,
    QListWidgetItem,
    QMainWindow,
    QMessageBox,
    QLineEdit,
    QComboBox,
    QAbstractItemView,
    QPushButton,
    QSlider,
    QVBoxLayout,
    QWidget,
)

from .artwork import load_track_artwork, load_track_metadata
from .history import clear_session, load_recent_tracks, load_session, save_recent_tracks, save_session
from .player import AudioPlayer


AUDIO_FILTER = (
    "Audio files (*.mp3 *.wav *.flac *.ogg *.m4a *.aac *.opus *.wma);;"
    "All files (*)"
)


def format_time(milliseconds: int) -> str:
    total_seconds = max(0, milliseconds // 1000)
    minutes, seconds = divmod(total_seconds, 60)
    hours, minutes = divmod(minutes, 60)
    return f"{hours:02}:{minutes:02}:{seconds:02}" if hours else f"{minutes:02}:{seconds:02}"


class MainWindow(QMainWindow):
    def __init__(self):
        super().__init__()

        self.setWindowTitle("VOID PLAYER")
        self._logo_path = Path(__file__).resolve().parent / "assets" / "void-player-logo.svg"
        if self._logo_path.is_file():
            self.setWindowIcon(QIcon(str(self._logo_path)))
        self.setMinimumSize(820, 600)
        self.resize(1040, 720)

        self.audio = AudioPlayer(self)
        self.playlist: list[str] = []
        self.current_index = -1
        self.seeking = False
        self.shuffle_enabled = False
        self.repeat_mode = 0
        self.repeat_enabled = False
        self._cover_glow = None
        self._settings = QSettings("Iceveil Studios", "VOID Player")
        saved_theme = self._settings.value("theme", "dark", type=str)
        # Migrate the four legacy themes to the new two-mode palette.
        if saved_theme.startswith("light-"):
            self.theme_name = "light"
        elif saved_theme in {"dark-blue", "dark-red", "dark"}:
            self.theme_name = "dark"
        elif saved_theme == "light":
            self.theme_name = "light"
        else:
            self.theme_name = "dark"
        self.accent_color = QColor("#F01835")
        self._base_accent = QColor(self.accent_color)

        self._build_ui()
        theme_index = self.theme_selector.findData(self.theme_name)
        self.theme_selector.setCurrentIndex(max(0, theme_index))
        self._connect_signals()
        self._apply_theme()
        self._update_artwork_glow()
        self._update_mode_buttons()
        self._update_cover_size()
        self.audio.set_volume(70)

    def _build_ui(self):
        central = QWidget(self)
        central.setObjectName("centralSurface")
        root = QVBoxLayout(central)
        root.setContentsMargins(25, 20, 25, 18)
        root.setSpacing(13)

        header = QHBoxLayout()
        brand_mark = QLabel()
        brand_mark.setObjectName("brandMark")
        if self._logo_path.is_file():
            brand_mark.setPixmap(
                QPixmap(str(self._logo_path)).scaled(
                    38, 38, Qt.AspectRatioMode.KeepAspectRatio,
                    Qt.TransformationMode.SmoothTransformation,
                )
            )
        brand = QLabel("VOID PLAYER")
        brand.setObjectName("brand")
        available_fonts = set(QFontDatabase.families())
        brand_font = next(
            (name for name in ("Aptos Display", "Segoe UI", "Trebuchet MS", "DejaVu Sans")
             if name in available_fonts),
            "Sans Serif",
        )
        title_font = QFont(brand_font, 19, QFont.Weight.Bold)
        title_font.setLetterSpacing(QFont.SpacingType.AbsoluteSpacing, 3)
        brand.setFont(title_font)

        version = QLabel("0.5.0")
        version.setObjectName("muted")
        brand_group = QWidget()
        brand_layout = QHBoxLayout(brand_group)
        brand_layout.setContentsMargins(0, 0, 0, 0)
        brand_layout.setSpacing(10)
        brand_layout.addWidget(brand_mark, alignment=Qt.AlignmentFlag.AlignVCenter)
        brand_layout.addWidget(brand, alignment=Qt.AlignmentFlag.AlignVCenter)
        header.addWidget(brand_group)
        header.addStretch()
        self.theme_selector = QComboBox()
        self.theme_selector.addItem("ESCURO", "dark")
        self.theme_selector.addItem("CLARO", "light")
        header.addWidget(self.theme_selector)
        self.sidebar_toggle_button = QPushButton("☷")
        self.sidebar_toggle_button.setToolTip("Mostrar / ocultar lista de reprodução")
        self.sidebar_toggle_button.setObjectName("iconButton")
        header.addWidget(self.sidebar_toggle_button)
        header.addWidget(version)
        root.addLayout(header)

        separator = QWidget()
        separator.setFixedHeight(1)
        separator.setObjectName("separator")
        root.addWidget(separator)

        content = QHBoxLayout()
        content.setSpacing(22)

        self.sidebar_panel = QWidget()
        sidebar = QVBoxLayout(self.sidebar_panel)
        sidebar.setContentsMargins(0, 0, 0, 0)
        sidebar.setSpacing(9)
        playlist_header = QHBoxLayout()
        playlist_title = QLabel("LISTA DE REPRODUÇÃO")
        playlist_title.setObjectName("sectionTitle")
        self.track_count = QLabel("0 MÚSICAS")
        self.track_count.setObjectName("muted")
        playlist_header.addWidget(playlist_title)
        playlist_header.addStretch()
        playlist_header.addWidget(self.track_count)
        sidebar.addLayout(playlist_header)

        self.search_input = QLineEdit()
        self.search_input.setPlaceholderText("⌕  Buscar músicas...")
        self.search_input.setClearButtonEnabled(True)
        sidebar.addWidget(self.search_input)

        self.playlist_widget = QListWidget()
        self.playlist_widget.setObjectName("playlist")
        self.playlist_widget.setSelectionMode(QAbstractItemView.SelectionMode.ExtendedSelection)
        self.playlist_widget.setMinimumWidth(250)
        self.playlist_widget.setIconSize(QSize(48, 48))
        self.playlist_widget.setSpacing(5)
        self.playlist_widget.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
        sidebar.addWidget(self.playlist_widget, 1)

        self.add_button = QPushButton("＋  ADICIONAR MÚSICAS")
        self.add_button.setObjectName("openButton")
        self.add_button.setMinimumHeight(40)
        sidebar.addWidget(self.add_button)

        playlist_actions = QHBoxLayout()
        self.remove_selected_button = QPushButton("−  EXCLUIR SELECIONADAS")
        self.remove_all_button = QPushButton("×  LIMPAR LISTA")
        playlist_actions.addWidget(self.remove_selected_button)
        playlist_actions.addWidget(self.remove_all_button)
        sidebar.addLayout(playlist_actions)
        content.addWidget(self.sidebar_panel, 1)

        player_panel = QVBoxLayout()
        player_panel.setSpacing(11)
        player_panel.addStretch(1)

        self.cover = QLabel("SEM CAPA")
        self.cover.setObjectName("cover")
        self.cover.setFixedSize(250, 250)
        self.cover.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self._cover_pixmap = None
        self.cover.setScaledContents(False)
        player_panel.addWidget(self.cover, alignment=Qt.AlignmentFlag.AlignHCenter)

        self.track_title = QLabel("NENHUMA MÚSICA SELECIONADA")
        self.track_title.setObjectName("trackTitle")
        self.track_title.setMaximumHeight(58)
        self.track_title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self.track_title.setWordWrap(True)
        self.track_subtitle = QLabel("ADICIONE MÚSICAS À SUA LISTA")
        self.track_subtitle.setObjectName("muted")
        self.track_subtitle.setAlignment(Qt.AlignmentFlag.AlignCenter)
        player_panel.addWidget(self.track_title)
        player_panel.addWidget(self.track_subtitle)

        self.progress = QSlider(Qt.Orientation.Horizontal)
        self.progress.setRange(0, 0)
        self.progress.setEnabled(False)
        self.progress.setMaximumWidth(760)
        player_panel.addWidget(self.progress, alignment=Qt.AlignmentFlag.AlignHCenter)

        time_container = QWidget()
        time_container.setMaximumWidth(760)
        time_row = QHBoxLayout(time_container)
        time_row.setContentsMargins(0, 0, 0, 0)
        self.current_time = QLabel("00:00")
        self.total_time = QLabel("00:00")
        self.current_time.setObjectName("muted")
        self.total_time.setObjectName("muted")
        time_row.addWidget(self.current_time)
        time_row.addStretch()
        time_row.addWidget(self.total_time)
        player_panel.addWidget(time_container, alignment=Qt.AlignmentFlag.AlignHCenter)

        controls = QHBoxLayout()
        controls.setSpacing(10)
        controls.addStretch()
        self.previous_button = QPushButton("|◀")
        self.previous_button.setToolTip("Música anterior")
        self.shuffle_button = QPushButton("⤨")
        self.shuffle_button.setObjectName("modeButton")
        self.shuffle_button.setCheckable(True)
        self.shuffle_button.setToolTip("Reproduzir em ordem aleatória")
        self.play_button = QPushButton("▶")
        self.play_button.setObjectName("playButton")
        self.play_button.setToolTip("Reproduzir / Pausar")
        self.next_button = QPushButton("▶|")
        self.next_button.setToolTip("Próxima música")
        self.repeat_button = QPushButton("↻")
        self.repeat_button.setObjectName("modeButton")
        self.repeat_button.setToolTip("Repetição: desligada")
        for button in (self.previous_button, self.shuffle_button, self.play_button,
                       self.repeat_button, self.next_button):
            button.setFixedSize(44, 42)
            controls.addWidget(button)
        self.play_button.setFixedSize(50, 46)
        controls.addStretch()
        player_panel.addLayout(controls)

        volume_row = QHBoxLayout()
        volume_label = QLabel("VOLUME")
        volume_label.setObjectName("muted")
        self.volume_slider = QSlider(Qt.Orientation.Horizontal)
        self.volume_slider.setRange(0, 100)
        self.volume_slider.setValue(70)
        self.volume_slider.setFixedWidth(280)
        volume_row.addWidget(volume_label)
        volume_row.addStretch()
        volume_row.addWidget(self.volume_slider)
        player_panel.addLayout(volume_row)
        player_panel.addStretch(1)

        content.addLayout(player_panel, 2)
        root.addLayout(content, 1)

        footer = QLabel("ICEVEIL STUDIOS")
        footer.setObjectName("footer")
        footer.setAlignment(Qt.AlignmentFlag.AlignCenter)
        root.addWidget(footer)
        self.setCentralWidget(central)

    def _connect_signals(self):
        self.add_button.clicked.connect(self._choose_files)
        self.play_button.clicked.connect(self._toggle_playback)
        self.previous_button.clicked.connect(self._previous_track)
        self.next_button.clicked.connect(self._next_track)
        self.shuffle_button.clicked.connect(self._toggle_shuffle)
        self.repeat_button.clicked.connect(self._cycle_repeat)
        self.playlist_widget.itemClicked.connect(self._play_selected_track)
        self.search_input.textChanged.connect(self._filter_playlist)
        self.remove_selected_button.clicked.connect(self._remove_selected_tracks)
        self.remove_all_button.clicked.connect(self._remove_all_tracks)
        self.sidebar_toggle_button.clicked.connect(self._toggle_sidebar)
        self.theme_selector.currentIndexChanged.connect(self._theme_selected)
        self.progress.sliderPressed.connect(self._begin_seek)
        self.progress.sliderReleased.connect(self._finish_seek)
        self.volume_slider.valueChanged.connect(self.audio.set_volume)

        self.audio.position_changed.connect(self._update_position)
        self.audio.duration_changed.connect(self._update_duration)
        self.audio.playback_state_changed.connect(self._update_play_button)
        self.audio.source_changed.connect(self._update_track_name)
        self.audio.error_occurred.connect(self._show_player_error)
        self.audio.track_ended.connect(self._handle_track_ended)

    def _sync_audio_queue(self):
        self.audio.set_queue(self.playlist, self.current_index)
        self.audio.set_shuffle(self.shuffle_enabled)
        self.audio.set_repeat_mode(self.repeat_mode)

    def offer_recent_tracks(self):
        session = load_session()
        if session:
            tracks = session["tracks"]
            dialog = QMessageBox(self)
            dialog.setWindowTitle("VOID PLAYER")
            dialog.setText(
                f"Encontramos uma sessão anterior com {len(tracks)} música(s).\n"
                "Deseja restaurar sua fila?"
            )
            dialog.setIcon(QMessageBox.Icon.Question)
            restore_button = dialog.addButton(
                "RESTAURAR SESSÃO", QMessageBox.ButtonRole.AcceptRole
            )
            new_button = dialog.addButton(
                "NOVA SESSÃO", QMessageBox.ButtonRole.ActionRole
            )
            dialog.addButton("CANCELAR", QMessageBox.ButtonRole.RejectRole)
            dialog.exec()

            if dialog.clickedButton() is restore_button:
                self.playlist = tracks
                self.current_index = session["current_index"]
                self.shuffle_enabled = session["shuffle"]
                self.repeat_mode = session.get("repeat_mode", 1 if session["repeat"] else 0)
                self.repeat_enabled = self.repeat_mode != 0
                self._sync_audio_queue()
                self._refresh_playlist()
                self._update_mode_buttons()
                self._apply_theme()
                self._load_current_track()
            elif dialog.clickedButton() is new_button:
                clear_session()
                self.playlist = []
                self.current_index = -1
                self._sync_audio_queue()
                self._refresh_playlist()
            return

        recent_tracks = load_recent_tracks()
        if recent_tracks:
            dialog = QMessageBox(self)
            dialog.setWindowTitle("VOID PLAYER")
            dialog.setText(
                f"Encontramos {len(recent_tracks)} música(s) no histórico recente.\n"
                "Deseja adicioná-las à fila?"
            )
            dialog.setIcon(QMessageBox.Icon.Question)
            recent_button = dialog.addButton(
                "ABRIR RECENTES", QMessageBox.ButtonRole.AcceptRole
            )
            dialog.addButton("COMEÇAR VAZIO", QMessageBox.ButtonRole.RejectRole)
            dialog.exec()
            if dialog.clickedButton() is recent_button:
                self.playlist = recent_tracks
                self.current_index = 0
                self._sync_audio_queue()
                self._refresh_playlist()
                self._load_current_track()

    def _choose_files(self):
        files, _ = QFileDialog.getOpenFileNames(
            self, "Adicionar arquivos de áudio", str(Path.home()), AUDIO_FILTER
        )
        if not files:
            return

        added = []
        for file_path in files:
            path = str(Path(file_path).expanduser().resolve())
            if path not in self.playlist and Path(path).is_file():
                self.playlist.append(path)
                added.append(path)

        if not added:
            return

        save_recent_tracks(added)
        self._sync_audio_queue()
        if self.current_index < 0:
            self.current_index = 0
            self._refresh_playlist()
            self._load_current_track()
        else:
            self._refresh_playlist()
            self._save_current_session()

    def _refresh_playlist(self):
        self.playlist_widget.clear()
        for index, path in enumerate(self.playlist):
            item = QListWidgetItem(Path(path).stem)
            item.setToolTip(path)
            item.setSizeHint(QSize(230, 62))
            item.setData(Qt.ItemDataRole.UserRole, index)
            artwork, _ = load_track_artwork(path)
            if artwork is not None:
                item.setIcon(QIcon(artwork.scaled(48, 48, Qt.AspectRatioMode.KeepAspectRatioByExpanding, Qt.TransformationMode.SmoothTransformation)))
            self.playlist_widget.addItem(item)
            if index == self.current_index:
                item.setText("▶  " + Path(path).stem)
        if 0 <= self.current_index < len(self.playlist):
            self.playlist_widget.setCurrentRow(self.current_index)
        self._filter_playlist(self.search_input.text())
        self.track_count.setText(
            f"{len(self.playlist)} MÚSICA" if len(self.playlist) == 1
            else f"{len(self.playlist)} MÚSICAS"
        )

    def _play_selected_track(self, item):
        index = item.data(Qt.ItemDataRole.UserRole)
        if isinstance(index, int) and 0 <= index < len(self.playlist):
            self.current_index = index
            self._load_current_track()

    def _load_current_track(self):
        if 0 <= self.current_index < len(self.playlist):
            self.audio.set_queue_index(self.current_index)
            self._refresh_playlist()
            self.audio.open_file(self.playlist[self.current_index])
            self._save_current_session()

    def _toggle_playback(self):
        if self.current_index < 0:
            self._choose_files()
        else:
            self.audio.toggle_playback()

    def _previous_track(self):
        if not self.playlist:
            return
        if self.audio.position() > 3000:
            self.audio.set_position(0)
            return
        self.current_index = self.audio.previous_track()
        if self.current_index >= 0:
            self._load_current_track()

    def _next_track(self):
        if not self.playlist:
            return
        self._advance_track()

    def _advance_track(self, track_ended=False):
        if not self.playlist:
            return

        next_index = self.audio.next_track(track_ended=track_ended)
        if next_index < 0:
            return

        self.current_index = next_index
        self._load_current_track()

    def _handle_track_ended(self):
        self._advance_track(track_ended=True)

    def _toggle_shuffle(self, checked):
        self.shuffle_enabled = checked
        self.audio.set_shuffle(checked)
        self._update_mode_buttons()
        self._save_current_session()

    def _cycle_repeat(self):
        self.repeat_mode = (self.repeat_mode + 1) % 3
        self.repeat_enabled = self.repeat_mode != 0
        self.audio.set_repeat_mode(self.repeat_mode)
        self._update_mode_buttons()
        self._save_current_session()

    def _update_mode_buttons(self):
        self.shuffle_button.setChecked(self.shuffle_enabled)
        self.shuffle_button.setToolTip(
            "Aleatório ligado" if self.shuffle_enabled else "Aleatório desligado"
        )
        repeat_labels = {
            0: "Repetição desligada",
            1: "Repetir música atual",
            2: "Repetir lista inteira",
        }
        self.repeat_button.setToolTip(repeat_labels[self.repeat_mode])
        self.repeat_button.setText("↻¹" if self.repeat_mode == 1 else "↻" if self.repeat_mode == 2 else "↻̸")
        self.repeat_button.setProperty("repeatMode", self.repeat_mode)
        self.repeat_button.style().unpolish(self.repeat_button)
        self.repeat_button.style().polish(self.repeat_button)

    def _save_current_session(self):
        if self.playlist and self.current_index >= 0:
            save_session(
                self.playlist,
                self.current_index,
                self.shuffle_enabled,
                self.repeat_enabled,
                repeat_mode=self.repeat_mode,
            )

    def _begin_seek(self):
        self.seeking = True

    def _finish_seek(self):
        self.seeking = False
        self.audio.set_position(self.progress.value())

    def _update_position(self, position):
        if not self.seeking:
            self.progress.setValue(position)
        self.current_time.setText(format_time(position))

    def _update_duration(self, duration):
        self.progress.setRange(0, max(0, duration))
        self.progress.setEnabled(duration > 0)
        self.total_time.setText(format_time(duration))

    def _update_track_name(self, file_path):
        path = Path(file_path)
        self.track_title.setText(path.stem)
        self.track_title.setToolTip(path.stem)
        title, artist, album = load_track_metadata(str(path))
        self.track_title.setText(title or path.stem)
        self.track_title.setToolTip(title or path.stem)
        self.track_subtitle.setText(
            f"{artist or 'artista desconhecido'}  ·  {album or 'álbum desconhecido'}"
        )
        pixmap, color = load_track_artwork(str(path))
        self._cover_pixmap = pixmap
        self._render_cover()
        self._set_accent(color or self._base_accent)

    def _render_cover(self):
        if self._cover_pixmap is None or self._cover_pixmap.isNull():
            self.cover.clear()
            self.cover.setText("NO ARTWORK")
            return

        # Keep the complete artwork visible; never crop or stretch it.
        scaled = self._cover_pixmap.scaled(
            self.cover.size(),
            Qt.AspectRatioMode.KeepAspectRatio,
            Qt.TransformationMode.SmoothTransformation,
        )
        self.cover.setPixmap(scaled)
        self.cover.setText("")

    def _update_cover_size(self):
        expanded = self.sidebar_panel.isHidden()
        max_width = int(self.width() * (0.48 if expanded else 0.31))
        max_height = int(self.height() * (0.49 if expanded else 0.34))
        max_width = max(180, max_width)
        max_height = max(160, max_height)

        if self._cover_pixmap is not None and not self._cover_pixmap.isNull():
            # Size the cover widget itself to the artwork aspect ratio.
            target = self._cover_pixmap.size().scaled(
                max_width, max_height, Qt.AspectRatioMode.KeepAspectRatio
            )
            self.cover.setFixedSize(target)
        else:
            fallback = min(220, max_width, max_height)
            self.cover.setFixedSize(fallback, fallback)
        self._render_cover()

    def resizeEvent(self, event):
        super().resizeEvent(event)
        if hasattr(self, "cover") and hasattr(self, "sidebar_panel"):
            self._update_cover_size()

    def _set_accent(self, color: QColor):
        self.accent_color = QColor(color)
        self._apply_style()
        self._update_artwork_glow()

    def _update_artwork_glow(self):
        if self._cover_glow is None:
            self._cover_glow = QGraphicsDropShadowEffect(self.cover)
            self.cover.setGraphicsEffect(self._cover_glow)
        self._cover_glow.setBlurRadius(48)
        self._cover_glow.setOffset(0, 0)
        glow_color = QColor(self.accent_color)
        glow_color.setAlpha(105)
        self._cover_glow.setColor(glow_color)

    def _update_play_button(self, state):
        from PySide6.QtMultimedia import QMediaPlayer
        self.play_button.setText(
            "Ⅱ" if state == QMediaPlayer.PlaybackState.PlayingState else "▶"
        )

    def _show_player_error(self, message):
        if message:
            QMessageBox.warning(self, "Void Player", message)

    def closeEvent(self, event):
        self._save_current_session()
        self.audio.shutdown()
        super().closeEvent(event)

    def _filter_playlist(self, query):
        needle = query.strip().casefold()
        for row in range(self.playlist_widget.count()):
            item = self.playlist_widget.item(row)
            item.setHidden(bool(needle) and needle not in item.text().casefold()
                           and needle not in item.toolTip().casefold())

    def _toggle_sidebar(self):
        visible = self.sidebar_panel.isHidden()
        self.sidebar_panel.setVisible(visible)
        self.sidebar_toggle_button.setToolTip(
            "Ocultar lista de reprodução" if visible else "Mostrar lista de reprodução"
        )
        self._update_cover_size()

    def _remove_selected_tracks(self):
        rows = sorted(
            {item.data(Qt.ItemDataRole.UserRole)
             for item in self.playlist_widget.selectedItems()},
            reverse=True,
        )
        self._remove_tracks(rows)

    def _remove_all_tracks(self):
        if not self.playlist:
            return
        answer = QMessageBox.question(
            self, "VOID PLAYER",
            "Remover todas as músicas da lista? Os arquivos originais não serão apagados.",
            QMessageBox.StandardButton.Yes | QMessageBox.StandardButton.No,
            QMessageBox.StandardButton.No,
        )
        if answer == QMessageBox.StandardButton.Yes:
            self._remove_tracks(list(range(len(self.playlist))), confirmed=True)

    def _remove_tracks(self, rows, confirmed=False):
        rows = sorted(
            {row for row in rows if isinstance(row, int) and 0 <= row < len(self.playlist)},
            reverse=True,
        )
        if not rows:
            return
        if not confirmed:
            answer = QMessageBox.question(
                self, "VOID PLAYER",
                f"Remover {len(rows)} música(s) da lista? Os arquivos originais serão preservados.",
                QMessageBox.StandardButton.Yes | QMessageBox.StandardButton.No,
                QMessageBox.StandardButton.No,
            )
            if answer != QMessageBox.StandardButton.Yes:
                return

        old_current = self.current_index
        removed_current = old_current in rows
        removed_before = sum(1 for row in rows if row < old_current)
        for row in rows:
            del self.playlist[row]

        if not self.playlist:
            self.audio.stop()
            self.current_index = -1
            self.track_title.setText("NENHUMA MÚSICA SELECIONADA")
            self.track_subtitle.setText("ADICIONE MÚSICAS À SUA LISTA")
            self._cover_pixmap = None
            self.cover.clear()
            self.cover.setText("SEM CAPA")
            self._set_accent(self._base_accent)
        elif removed_current:
            self.current_index = min(min(rows), len(self.playlist) - 1)
        else:
            self.current_index = max(0, old_current - removed_before)

        self._sync_audio_queue()
        self._refresh_playlist()
        if self.playlist and removed_current:
            self._load_current_track()
        else:
            self._save_current_session()
        if not self.playlist:
            clear_session()

    def _theme_selected(self, _index):
        theme = self.theme_selector.currentData()
        if theme:
            self.theme_name = theme
            self._settings.setValue("theme", theme)
            self._apply_theme()

    def _apply_theme(self):
        themes = {
            "dark": ("#090708", "#1B1012", "#F01835"),
            "light": ("#F1EEEE", "#FFFFFF", "#F01835"),
        }
        background, panel, accent = themes.get(
            self.theme_name, themes["dark"]
        )
        self._theme_background = background
        self._theme_panel = panel
        self._base_accent = QColor(accent)
        if not self.playlist or self.current_index < 0:
            self._set_accent(self._base_accent)
        else:
            current = self.playlist[self.current_index]
            _, color = load_track_artwork(current)
            self._set_accent(color or self._base_accent)

    def _apply_style(self):
        accent = self.accent_color.name()
        accent_hover = self.accent_color.lighter(118).name()
        red, green, blue, _ = self.accent_color.getRgb()
        ambient_glow = f"rgba({red}, {green}, {blue}, 58)"
        side_glow = f"rgba({red}, {green}, {blue}, 38)"
        soft_glow = f"rgba({red}, {green}, {blue}, 13)"
        light_theme = self.theme_name == "light"
        background = getattr(self, "_theme_background", "#090708")
        panel = getattr(self, "_theme_panel", "#1B1012")
        foreground = "#21191A" if light_theme else "#F2EDEE"
        muted = "#76696B" if light_theme else "#9D8E91"
        border = "#D8CBCD" if light_theme else "#382126"
        self.setStyleSheet(f"""
            QMainWindow {{
                background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                    stop:0 {side_glow}, stop:0.18 {soft_glow},
                    stop:0.50 {background}, stop:0.82 {soft_glow},
                    stop:1 {side_glow});
                color: {foreground};
            }}
            QWidget {{
                background-color: transparent;
                color: {foreground};
                font-family: "Segoe UI", "DejaVu Sans", sans-serif;
                font-size: 9pt;
            }}
            QWidget#centralSurface {{
                background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                    stop:0 {side_glow}, stop:0.18 {soft_glow},
                    stop:0.50 {background}, stop:0.82 {soft_glow},
                    stop:1 {side_glow});
                color: {foreground};
            }}
            QLabel#brandMark {{
                background: transparent; padding: 0; border: none;
            }}
            QLabel#brand {{
                color: {foreground}; font-size: 19pt; font-weight: 800;
                padding: 7px 13px; border-radius: 9px;
                background: qlineargradient(x1:0,y1:0,x2:1,y2:0,
                    stop:0 {ambient_glow}, stop:1 rgba(0,0,0,0));
            }}
            QLabel#sectionTitle {{ color: {foreground}; font-weight: 800; letter-spacing: 1px; }}
            QLabel#trackTitle {{ color: {foreground}; font-size: 13pt; font-weight: 700; }}
            QLabel#muted, QLabel#footer {{ color: {muted}; font-size: 8pt; letter-spacing: 1px; }}
            QLabel#cover {{ background: {panel}; color: {muted}; border: 1px solid {border};
                border-radius: 12px; font-size: 8pt; letter-spacing: 2px; font-weight: 700; }}
            QWidget#separator {{ background: {border}; }}
            QListWidget#playlist, QLineEdit {{
                background: {panel}; border: 1px solid {border}; border-radius: 10px;
                padding: 7px; outline: 0; color: {foreground};
            }}
            QListWidget#playlist::item {{ color: {foreground}; padding: 10px 8px; border-radius: 7px; margin: 2px 0; }}
            QListWidget#playlist::item:selected {{ background: {ambient_glow}; border-left: 3px solid {accent}; }}
            QPushButton, QComboBox {{
                background: {panel}; color: {foreground}; border: 1px solid {border};
                border-radius: 10px; padding: 8px 11px; font-weight: 700;
            }}
            QPushButton:hover, QComboBox:hover {{ border-color: {accent}; background: {ambient_glow}; }}
            QPushButton:checked {{ background: {ambient_glow}; border-color: {accent}; }}
            QPushButton#iconButton {{ min-width: 34px; max-width: 34px; min-height: 34px; max-height: 34px; padding: 0; border-radius: 17px; }}
            QPushButton#openButton {{ background: {panel}; border: 1px solid {accent}; color: {foreground}; letter-spacing: 1px; }}
            QPushButton#playButton {{ background: {accent}; color: white; border: 1px solid {accent}; font-size: 15pt; border-radius: 22px; }}
            QPushButton#playButton:hover {{ background: {accent_hover}; }}
            QPushButton#modeButton {{ min-width: 42px; max-width: 42px;
                min-height: 40px; max-height: 40px; padding: 0; }}
            QSlider::groove:horizontal {{ background: {border}; height: 5px; border-radius: 2px; }}
            QSlider::handle:horizontal {{ background: {foreground}; width: 12px; margin: -4px 0; border-radius: 6px; }}
            QSlider::sub-page:horizontal {{ background: {accent}; }}
        """)

