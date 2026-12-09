//! GTK4/libadwaita desktop shell for the Linux-native VOID PLAYER.

use std::cell::RefCell;
use std::path::{Path, PathBuf};
use std::rc::Rc;

use adw::prelude::*;

use crate::audio::{AudioPlayer, PlaybackEvent};
use crate::library::Library;
use crate::metadata::{read_track, TrackMetadata};
use crate::model::{PlayerSettings, SessionSnapshot};
use crate::persistence::DataStore;

struct PlayerState {
    library: Library,
    audio: Option<AudioPlayer>,
    store: Option<DataStore>,
    settings: PlayerSettings,
    playlist: gtk::ListBox,
    status: gtk::Label,
    cover: gtk::Picture,
    title: gtk::Label,
    subtitle: gtk::Label,
    count: gtk::Label,
    progress: gtk::Scale,
    current_time: gtk::Label,
    total_time: gtk::Label,
    play_button: gtk::Button,
    metadata: TrackMetadata,
    playing: bool,
    seeking: bool,
}

pub fn run() {
    let application = adw::Application::builder()
        .application_id("com.iceveilstudios.VoidPlayer")
        .build();
    application.connect_activate(build_window);
    application.run();
}

fn build_window(application: &adw::Application) {
    install_style();
    let playlist = gtk::ListBox::new();
    playlist.set_selection_mode(gtk::SelectionMode::Multiple);
    playlist.add_css_class("playlist");
    playlist.set_vexpand(true);

    let status = gtk::Label::new(Some("PRONTO PARA REPRODUZIR"));
    status.set_xalign(0.0);
    status.add_css_class("muted");

    let cover = gtk::Picture::new();
    cover.set_size_request(340, 340);
    cover.set_can_shrink(true);
    cover.add_css_class("cover");
    let title = gtk::Label::new(Some("NENHUMA MÚSICA SELECIONADA"));
    title.set_wrap(true);
    title.set_max_width_chars(38);
    title.set_justify(gtk::Justification::Center);
    title.add_css_class("track-title");
    let subtitle = gtk::Label::new(Some("ADICIONE MÚSICAS À SUA LISTA"));
    subtitle.set_wrap(true);
    subtitle.set_justify(gtk::Justification::Center);
    subtitle.add_css_class("track-subtitle");
    let count = gtk::Label::new(Some("0 MÚSICAS"));
    count.add_css_class("muted");

    let store = DataStore::discover().ok();
    let settings = store
        .as_ref()
        .and_then(|s| s.load_settings().ok())
        .unwrap_or_default()
        .normalized();
    let mut library = Library::new();
    let restored = store.as_ref().and_then(|s| s.load_session().ok().flatten());
    if let Some(session) = restored.as_ref() {
        library.add(session.tracks.iter().map(PathBuf::from));
        library.set_current(session.current_index);
    }
    let audio = AudioPlayer::new().ok();
    if let Some(player) = audio.as_ref() {
        player.set_volume(settings.volume);
    }

    let progress = gtk::Scale::with_range(gtk::Orientation::Horizontal, 0.0, 1.0, 1.0);
    progress.set_draw_value(false);
    progress.set_hexpand(true);
    progress.set_sensitive(false);
    let current_time = gtk::Label::new(Some("00:00"));
    let total_time = gtk::Label::new(Some("00:00"));
    current_time.add_css_class("muted");
    total_time.add_css_class("muted");
    let play_button = gtk::Button::with_label("▶");
    play_button.add_css_class("play-button");

    let state = Rc::new(RefCell::new(PlayerState {
        library,
        audio,
        store,
        settings: settings.clone(),
        playlist: playlist.clone(),
        status: status.clone(),
        cover: cover.clone(),
        title: title.clone(),
        subtitle: subtitle.clone(),
        count: count.clone(),
        progress: progress.clone(),
        current_time: current_time.clone(),
        total_time: total_time.clone(),
        play_button: play_button.clone(),
        metadata: TrackMetadata::default(),
        playing: false,
        seeking: false,
    }));

    let root = gtk::Box::new(gtk::Orientation::Vertical, 12);
    root.add_css_class("void-root");
    root.set_margin_top(18);
    root.set_margin_bottom(14);
    root.set_margin_start(22);
    root.set_margin_end(22);

    let header = gtk::Box::new(gtk::Orientation::Horizontal, 8);
    header.add_css_class("void-header");
    header.set_hexpand(true);
    header.set_margin_top(2);
    header.set_margin_bottom(2);
    let brand = gtk::Label::new(Some("V O I D   P L A Y E R"));
    brand.set_xalign(0.0);
    brand.add_css_class("brand");
    let sidebar_toggle = gtk::Button::with_label("☰");
    sidebar_toggle.add_css_class("header-button");
    sidebar_toggle.set_tooltip_text(Some("Mostrar / ocultar playlist"));
    let settings_button = gtk::Button::with_label("⚙");
    settings_button.add_css_class("header-button");
    settings_button.set_tooltip_text(Some("Mostrar / ocultar ajustes rápidos"));
    let header_spacer = gtk::Box::new(gtk::Orientation::Horizontal, 0);
    header_spacer.set_hexpand(true);
    header.append(&brand);
    header.append(&header_spacer);
    header.append(&settings_button);
    header.append(&sidebar_toggle);

    let divider = gtk::Separator::new(gtk::Orientation::Horizontal);
    let content = gtk::Box::new(gtk::Orientation::Horizontal, 20);
    content.set_vexpand(true);

    let sidebar = gtk::Box::new(gtk::Orientation::Vertical, 10);
    sidebar.set_size_request(280, -1);
    sidebar.set_visible(false);
    let section = gtk::Box::new(gtk::Orientation::Horizontal, 8);
    let section_title = gtk::Label::new(Some("LISTA DE REPRODUÇÃO"));
    section_title.add_css_class("section-title");
    section_title.set_hexpand(true);
    section_title.set_xalign(0.0);
    section.append(&section_title);
    section.append(&count);
    let search = gtk::SearchEntry::new();
    search.set_placeholder_text(Some("Buscar músicas..."));
    let scroller = gtk::ScrolledWindow::new();
    scroller.set_policy(gtk::PolicyType::Never, gtk::PolicyType::Automatic);
    scroller.set_vexpand(true);
    scroller.set_child(Some(&playlist));
    scroller.add_css_class("playlist-frame");
    let add_button = gtk::Button::with_label("＋  ADICIONAR ARQUIVOS");
    add_button.add_css_class("open-button");
    let add_folder_button = gtk::Button::with_label("▣  ADICIONAR PASTA");
    add_folder_button.add_css_class("open-button");
    let add_actions = gtk::Box::new(gtk::Orientation::Vertical, 8);
    add_button.set_hexpand(true);
    add_folder_button.set_hexpand(true);
    add_actions.append(&add_button);
    add_actions.append(&add_folder_button);
    let list_actions = gtk::Box::new(gtk::Orientation::Horizontal, 8);
    let remove_button = gtk::Button::with_label("−  EXCLUIR SELECIONADAS");
    let clear_button = gtk::Button::with_label("×  LIMPAR LISTA");
    list_actions.append(&remove_button);
    list_actions.append(&clear_button);
    sidebar.append(&section);
    sidebar.append(&search);
    sidebar.append(&scroller);
    sidebar.append(&add_actions);
    sidebar.append(&list_actions);

    let player_panel = gtk::Box::new(gtk::Orientation::Vertical, 18);
    player_panel.add_css_class("player-panel");
    player_panel.set_hexpand(true);
    player_panel.set_valign(gtk::Align::Center);
    player_panel.set_margin_start(10);
    player_panel.set_margin_end(10);
    cover.set_halign(gtk::Align::Center);
    title.set_halign(gtk::Align::Center);
    subtitle.set_halign(gtk::Align::Center);
    player_panel.append(&cover);
    player_panel.append(&title);
    player_panel.append(&subtitle);
    let time_row = gtk::Box::new(gtk::Orientation::Horizontal, 8);
    time_row.append(&current_time);
    time_row.append(&progress);
    time_row.append(&total_time);
    player_panel.append(&time_row);

    let controls = gtk::Box::new(gtk::Orientation::Horizontal, 12);
    controls.set_halign(gtk::Align::Center);
    controls.add_css_class("transport-controls");
    let shuffle = gtk::ToggleButton::with_label("⤨");
    shuffle.set_tooltip_text(Some("Reprodução aleatória"));
    shuffle.set_active(settings.shuffle);
    shuffle.add_css_class("mode-button");
    let previous = gtk::Button::with_label("|◀");
    let next = gtk::Button::with_label("▶|");
    previous.set_tooltip_text(Some("Música anterior"));
    next.set_tooltip_text(Some("Próxima música"));
    previous.add_css_class("transport-button");
    next.add_css_class("transport-button");
    play_button.set_tooltip_text(Some("Reproduzir / pausar"));
    let repeat = gtk::Button::with_label("↻");
    repeat.set_tooltip_text(Some("Alternar repetição: desligada, uma música ou lista"));
    repeat.add_css_class("mode-button");
    controls.append(&shuffle);
    controls.append(&previous);
    controls.append(&play_button);
    controls.append(&next);
    controls.append(&repeat);
    player_panel.append(&controls);

    let volume_row = gtk::Box::new(gtk::Orientation::Horizontal, 10);
    let volume_label = gtk::Label::new(Some("VOLUME"));
    volume_label.add_css_class("muted");
    let volume = gtk::Scale::with_range(gtk::Orientation::Horizontal, 0.0, 1.0, 0.01);
    volume.set_value(settings.volume);
    volume.set_draw_value(false);
    volume.set_hexpand(true);
    volume_row.append(&volume_label);
    volume_row.append(&volume);
    volume_row.set_visible(false);
    player_panel.append(&volume_row);

    content.append(&sidebar);
    content.append(&player_panel);
    let footer = gtk::Label::new(Some("ICEVEIL STUDIOS"));
    footer.add_css_class("footer");
    root.append(&header);
    root.append(&divider);
    root.append(&content);
    root.append(&status);
    root.append(&footer);

    let window = adw::ApplicationWindow::builder()
        .application(application)
        .title("VOID PLAYER")
        .default_width(920)
        .default_height(760)
        .decorated(true)
        .resizable(true)
        .build();
    window.set_decorated(true);
    window.set_resizable(true);
    window.set_content(Some(&root));

    rebuild_playlist(&state.borrow().library, &playlist, "");
    refresh_track_panel(&state, None);

    let state_add = state.clone();
    let parent = window.clone();
    add_button.connect_clicked(move |_| choose_files(&parent, &state_add));

    let state_add_folder = state.clone();
    let parent_folder = window.clone();
    add_folder_button.connect_clicked(move |_| choose_folder(&parent_folder, &state_add_folder));

    let state_search = state.clone();
    let list_search = playlist.clone();
    search.connect_search_changed(move |entry| {
        let library = state_search.borrow().library.clone();
        rebuild_playlist(&library, &list_search, entry.text().as_str());
    });

    let state_select = state.clone();
    playlist.connect_row_activated(move |_, row| {
        if let Ok(index) = row.widget_name().parse::<usize>() {
            select_and_play(&state_select, index);
        }
    });

    let state_remove = state.clone();
    remove_button.connect_clicked(move |_| {
        let selected = state_remove.borrow().playlist.selected_rows();
        let mut indices = selected
            .iter()
            .filter_map(|row| row.widget_name().parse::<usize>().ok())
            .collect::<Vec<_>>();
        indices.sort_unstable_by(|a, b| b.cmp(a));
        if indices.is_empty() {
            return;
        }
        {
            let mut p = state_remove.borrow_mut();
            for index in indices {
                p.library.remove(index);
            }
            p.playing = false;
            if let Some(audio) = p.audio.as_ref() {
                let _ = audio.stop();
            }
        }
        refresh_all(&state_remove, "");
        let _ = save_all(&state_remove);
    });

    let state_clear = state.clone();
    clear_button.connect_clicked(move |_| {
        let mut p = state_clear.borrow_mut();
        p.library.clear();
        p.playing = false;
        if let Some(audio) = p.audio.as_ref() {
            let _ = audio.stop();
        }
        drop(p);
        refresh_all(&state_clear, "");
        let _ = save_all(&state_clear);
    });

    let state_play = state.clone();
    play_button.connect_clicked(move |_| toggle_playback(&state_play));

    let state_prev = state.clone();
    previous.connect_clicked(move |_| {
        let index = {
            let p = state_prev.borrow();
            if p.audio
                .as_ref()
                .and_then(AudioPlayer::position_seconds)
                .unwrap_or(0)
                > 3
            {
                if let Some(a) = p.audio.as_ref() {
                    let _ = a.seek_seconds(0);
                }
                return;
            }
            p.library.previous_index()
        };
        if let Some(index) = index {
            select_and_play(&state_prev, index);
        }
    });

    let state_next = state.clone();
    next.connect_clicked(move |_| advance_track(&state_next, false));

    let state_shuffle = state.clone();
    shuffle.connect_toggled(move |button| {
        state_shuffle.borrow_mut().settings.shuffle = button.is_active();
        let _ = save_all(&state_shuffle);
    });

    let state_repeat = state.clone();
    repeat.connect_clicked(move |button| {
        let label = {
            let mut p = state_repeat.borrow_mut();
            p.settings.repeat_mode = (p.settings.repeat_mode + 1) % 3;
            match p.settings.repeat_mode {
                1 => "↻¹",
                2 => "↻∞",
                _ => "↻",
            }
        };
        button.set_label(label);
        let _ = save_all(&state_repeat);
    });
    repeat.set_label(match settings.repeat_mode {
        1 => "↻¹",
        2 => "↻∞",
        _ => "↻",
    });

    let state_volume = state.clone();
    volume.connect_value_changed(move |scale| {
        let mut p = state_volume.borrow_mut();
        p.settings.volume = scale.value();
        if let Some(audio) = p.audio.as_ref() {
            audio.set_volume(scale.value());
        }
        drop(p);
        let _ = save_settings(&state_volume);
    });

    let state_seek = state.clone();
    progress.connect_change_value(move |_, _, value| {
        let p = state_seek.borrow();
        if let Some(audio) = p.audio.as_ref() {
            let _ = audio.seek_seconds(value.max(0.0) as u64);
        }
        gtk::glib::Propagation::Proceed
    });

    let sidebar_toggle_panel = sidebar.clone();
    sidebar_toggle.connect_clicked(move |_| {
        sidebar_toggle_panel.set_visible(!sidebar_toggle_panel.is_visible())
    });

    let volume_settings = volume_row.clone();
    settings_button.connect_clicked(move |_| {
        volume_settings.set_visible(!volume_settings.is_visible());
    });

    let state_tick = state.clone();
    gtk::glib::timeout_add_seconds_local(1, move || {
        let p = state_tick.borrow_mut();
        if let Some(audio) = p.audio.as_ref() {
            if let Some(position) = audio.position_seconds() {
                p.current_time.set_text(&format_time(position));
                if !p.seeking {
                    p.progress.set_value(position as f64);
                }
            }
            if let Some(duration) = audio.duration_seconds() {
                p.progress.set_range(0.0, duration.max(1) as f64);
                p.progress.set_sensitive(true);
                p.total_time.set_text(&format_time(duration));
            }
            match audio.poll_event() {
                Some(PlaybackEvent::EndOfStream) => {
                    drop(p);
                    advance_track(&state_tick, true);
                    return gtk::glib::ControlFlow::Continue;
                }
                Some(PlaybackEvent::Error(error)) => p.status.set_text(&error),
                None => {}
            }
        }
        gtk::glib::ControlFlow::Continue
    });

    let state_close = state.clone();
    window.connect_close_request(move |_| {
        let _ = save_all(&state_close);
        gtk::glib::Propagation::Proceed
    });

    if state.borrow().audio.is_none() {
        status.set_text("GSTREAMER INDISPONÍVEL — INTERFACE ABERTA SEM ÁUDIO");
    } else if restored.is_some() {
        status.set_text("SESSÃO ANTERIOR RESTAURADA");
    }
    window.present();
}

fn install_style() {
    let provider = gtk::CssProvider::new();
    provider.load_from_data(CSS);
    if let Some(display) = gtk::gdk::Display::default() {
        gtk::style_context_add_provider_for_display(
            &display,
            &provider,
            gtk::STYLE_PROVIDER_PRIORITY_APPLICATION,
        );
    }
}

const CSS: &str = r#"
.void-root { background: #090910; color: #F1EDF0; border: none; outline: none; box-shadow: none; }
window { border: none; outline: none; box-shadow: none; }
.void-header { background: #090910; color: #F1EDF0; border: 0; outline: none; box-shadow: none; padding: 4px 10px; }
.brand-header { padding: 6px 2px 14px 2px; }
.header-button { min-width: 38px; min-height: 38px; padding: 6px; font-size: 17px; }
.player-panel { padding: 10px 18px; }
.track-subtitle { color: #D5C8CE; opacity: 0.78; font-size: 12px; letter-spacing: 0.7px; }
.brand { color: #F1EDF0; font-size: 22px; font-weight: 900; letter-spacing: 4px; }
.section-title { color: #F1EDF0; font-weight: 800; letter-spacing: 1px; }
.muted { color: #D5C8CE; opacity: 0.72; font-size: 11px; letter-spacing: 1px; }
.footer { color: #D5C8CE; opacity: 0.42; font-size: 10px; letter-spacing: 2px; padding-top: 4px; }
.track-title { color: #F1EDF0; font-size: 21px; font-weight: 800; letter-spacing: 0.5px; }
.cover { background: #261016; border: 1px solid #4b202b; border-radius: 14px; }
.time-row { padding: 0 4px; }
.playlist-frame { background-color: #111017; border: 1px solid #38202a; border-radius: 14px; padding: 8px; }
.playlist-frame > viewport, .playlist, .playlist > row { background-color: transparent; }
.playlist row { color: #F1EDF0; background-color: #171018; border-radius: 8px; margin: 3px 0; padding: 10px; }
.playlist row:selected { background: #381923; border-left: 3px solid #B94358; }
button, entry, searchentry { background: #171018; color: #F1EDF0; border: 1px solid #38202a; border-radius: 10px; padding: 8px 12px; }
button:hover { background: #261016; border-color: #B94358; }
.open-button { background: #261016; border-color: #B94358; font-weight: 800; letter-spacing: 1px; padding: 12px; }
.transport-controls { margin-top: 4px; }
.transport-button, .mode-button { background: transparent; color: #D5C8CE; border: 0; min-width: 42px; min-height: 42px; padding: 8px; font-size: 18px; }
.transport-button:hover, .mode-button:hover { background: #261016; color: #F1EDF0; }
.mode-button:checked { background: #381923; color: #E46A7D; }
.play-button { background: #B94358; color: #ffffff; border: 0; border-radius: 28px; min-width: 64px; min-height: 58px; font-size: 22px; }
.play-button:hover { background: #D05267; }
scale trough { background: #38202a; min-height: 5px; border-radius: 4px; }
scale highlight { background: #B94358; }
scale slider { background: #F1EDF0; min-width: 14px; min-height: 14px; }
"#;

fn apply_theme(theme: &str) {
    let css = match theme {
        "dark-blue" => ".void-root { background: #070b14; color: #eeeeee; }",
        "light-blue" => ".void-root { background: #eaf1f8; color: #202631; }",
        "light-red" => ".void-root { background: #f8eded; color: #302326; }",
        _ => ".void-root { background: #120809; color: #eeeeee; }",
    };
    let provider = gtk::CssProvider::new();
    provider.load_from_data(css);
    if let Some(display) = gtk::gdk::Display::default() {
        gtk::style_context_add_provider_for_display(
            &display,
            &provider,
            gtk::STYLE_PROVIDER_PRIORITY_APPLICATION + 1,
        );
    }
}

fn choose_files(parent: &adw::ApplicationWindow, state: &Rc<RefCell<PlayerState>>) {
    let dialog = gtk::FileChooserDialog::new(
        Some("Adicionar arquivos de áudio"),
        Some(parent),
        gtk::FileChooserAction::Open,
        &[
            ("Cancelar", gtk::ResponseType::Cancel),
            ("Adicionar", gtk::ResponseType::Accept),
        ],
    );
    dialog.set_modal(true);
    dialog.set_select_multiple(true);
    let filter = gtk::FileFilter::new();
    filter.set_name(Some("Arquivos de áudio"));
    for pattern in [
        "*.mp3", "*.ogg", "*.oga", "*.flac", "*.wav", "*.m4a", "*.aac", "*.opus", "*.aiff", "*.wma",
    ] {
        filter.add_pattern(pattern);
    }
    dialog.add_filter(&filter);
    let state_response = state.clone();
    dialog.connect_response(move |dialog, response| {
        if response == gtk::ResponseType::Accept {
            let files = dialog.files();
            let mut paths = Vec::new();
            for i in 0..files.n_items() {
                if let Some(item) = files.item(i) {
                    if let Ok(file) = item.downcast::<gtk::gio::File>() {
                        if let Some(path) = file.path() {
                            paths.push(path);
                        }
                    }
                }
            }
            let added = state_response.borrow_mut().library.add(paths);
            refresh_all(&state_response, "");
            let status = state_response.borrow().status.clone();
            status.set_text(&format!("{added} MÚSICA(S) ADICIONADA(S)"));
            let _ = save_all(&state_response);
        }
        dialog.close();
    });
    dialog.show();
}

fn choose_folder(parent: &adw::ApplicationWindow, state: &Rc<RefCell<PlayerState>>) {
    let dialog = gtk::FileChooserDialog::new(
        Some("Adicionar pasta de músicas"),
        Some(parent),
        gtk::FileChooserAction::SelectFolder,
        &[
            ("Cancelar", gtk::ResponseType::Cancel),
            ("Adicionar pasta", gtk::ResponseType::Accept),
        ],
    );
    dialog.set_modal(true);
    let state_response = state.clone();
    dialog.connect_response(move |dialog, response| {
        if response == gtk::ResponseType::Accept {
            if let Some(folder) = dialog.file().and_then(|file| file.path()) {
                let mut paths = Vec::new();
                collect_audio_files(&folder, &mut paths);
                paths.sort();
                let added = state_response.borrow_mut().library.add(paths);
                refresh_all(&state_response, "");
                let status = state_response.borrow().status.clone();
                status.set_text(&format!("{added} MÚSICA(S) ADICIONADA(S) DA PASTA"));
                let _ = save_all(&state_response);
            }
        }
        dialog.close();
    });
    dialog.show();
}

fn collect_audio_files(directory: &Path, paths: &mut Vec<PathBuf>) {
    let Ok(entries) = std::fs::read_dir(directory) else {
        return;
    };

    for entry in entries.flatten() {
        let path = entry.path();
        let Ok(file_type) = entry.file_type() else {
            continue;
        };

        if file_type.is_dir() {
            collect_audio_files(&path, paths);
        } else if file_type.is_file() {
            let supported = path
                .extension()
                .and_then(|extension| extension.to_str())
                .map(|extension| {
                    matches!(
                        extension.to_ascii_lowercase().as_str(),
                        "mp3"
                            | "ogg"
                            | "oga"
                            | "flac"
                            | "wav"
                            | "m4a"
                            | "aac"
                            | "opus"
                            | "aiff"
                            | "wma"
                    )
                })
                .unwrap_or(false);

            if supported {
                paths.push(path);
            }
        }
    }
}

fn rebuild_playlist(library: &Library, playlist: &gtk::ListBox, query: &str) {
    while let Some(child) = playlist.first_child() {
        playlist.remove(&child);
    }
    let query = query.trim().to_lowercase();
    for (index, path) in library.tracks().iter().enumerate() {
        let name = path.file_stem().unwrap_or_default().to_string_lossy();
        let full = path.to_string_lossy();
        if !query.is_empty()
            && !name.to_lowercase().contains(&query)
            && !full.to_lowercase().contains(&query)
        {
            continue;
        }
        let label = gtk::Label::new(Some(&format!("♪  {name}")));
        label.set_xalign(0.0);
        label.set_ellipsize(gtk::pango::EllipsizeMode::End);
        let row = gtk::ListBoxRow::new();
        row.set_widget_name(&index.to_string());
        row.set_child(Some(&label));
        playlist.append(&row);
    }
}

fn refresh_all(state: &Rc<RefCell<PlayerState>>, query: &str) {
    let (library, playlist, count) = {
        let p = state.borrow();
        (p.library.clone(), p.playlist.clone(), p.count.clone())
    };
    rebuild_playlist(&library, &playlist, query);
    count.set_text(&format!("{} MÚSICA(S)", library.tracks().len()));
    refresh_track_panel(state, None);
}

fn refresh_track_panel(state: &Rc<RefCell<PlayerState>>, path: Option<PathBuf>) {
    let current = path.or_else(|| {
        state
            .borrow()
            .library
            .current_track()
            .map(Path::to_path_buf)
    });
    let Some(path) = current else {
        let p = state.borrow();
        p.title.set_text("NENHUMA MÚSICA SELECIONADA");
        p.subtitle.set_text("ADICIONE MÚSICAS À SUA LISTA");
        p.cover.set_paintable(gtk::gdk::Paintable::NONE);
        p.progress.set_range(0.0, 1.0);
        p.progress.set_sensitive(false);
        return;
    };
    let metadata = read_track(&path);
    let mut p = state.borrow_mut();
    p.title.set_text(&metadata.title);
    p.title.set_tooltip_text(Some(&metadata.title));
    p.subtitle
        .set_text(&format!("{}  ·  {}", metadata.artist, metadata.album));
    if let Some(bytes) = metadata.artwork.as_ref() {
        let loader = gtk::gdk_pixbuf::PixbufLoader::new();
        let texture = loader
            .write(bytes)
            .and_then(|()| loader.close())
            .ok()
            .and_then(|()| loader.pixbuf())
            .map(|pixbuf| gtk::gdk::Texture::for_pixbuf(&pixbuf));
        if let Some(texture) = texture {
            p.cover.set_paintable(Some(&texture));
        } else {
            p.cover.set_paintable(gtk::gdk::Paintable::NONE);
        }
    } else {
        p.cover.set_paintable(gtk::gdk::Paintable::NONE);
    }
    p.metadata = metadata;
}

fn select_and_play(state: &Rc<RefCell<PlayerState>>, index: usize) {
    let path = {
        let mut p = state.borrow_mut();
        if !p.library.set_current(index) {
            return;
        }
        p.library.current_track().map(Path::to_path_buf)
    };
    refresh_all(state, "");
    if let Some(path) = path {
        let result = {
            let p = state.borrow();
            p.audio
                .as_ref()
                .ok_or_else(|| "GStreamer indisponível".to_owned())
                .and_then(|audio| {
                    let uri = gtk::gio::File::for_path(&path).uri().to_string();
                    audio.open_uri(&uri).and_then(|_| audio.play())
                })
        };
        let mut p = state.borrow_mut();
        match result {
            Ok(()) => {
                p.playing = true;
                p.play_button.set_label("Ⅱ");
                p.status.set_text(&format!(
                    "REPRODUZINDO: {}",
                    path.file_name().unwrap_or_default().to_string_lossy()
                ));
                p.progress.set_value(0.0);
                p.current_time.set_text("00:00");
                p.total_time.set_text("00:00");
            }
            Err(error) => p.status.set_text(&error),
        }
        drop(p);
        let _ = save_all(state);
    }
}

fn toggle_playback(state: &Rc<RefCell<PlayerState>>) {
    let (has_track, playing) = {
        let p = state.borrow();
        (p.library.current_track().is_some(), p.playing)
    };
    if !has_track {
        state
            .borrow()
            .status
            .set_text("ADICIONE UMA MÚSICA PRIMEIRO");
        return;
    }
    if !playing {
        let result = {
            let p = state.borrow();
            p.audio
                .as_ref()
                .ok_or_else(|| "GStreamer indisponível".to_owned())
                .and_then(AudioPlayer::play)
        };
        let mut p = state.borrow_mut();
        match result {
            Ok(()) => {
                p.playing = true;
                p.play_button.set_label("Ⅱ");
                p.status.set_text("REPRODUZINDO");
            }
            Err(error) => p.status.set_text(&error),
        }
    } else {
        let result = {
            let p = state.borrow();
            p.audio
                .as_ref()
                .ok_or_else(|| "GStreamer indisponível".to_owned())
                .and_then(AudioPlayer::pause)
        };
        let mut p = state.borrow_mut();
        match result {
            Ok(()) => {
                p.playing = false;
                p.play_button.set_label("▶");
                p.status.set_text("PAUSADO");
            }
            Err(error) => p.status.set_text(&error),
        }
    }
}

fn advance_track(state: &Rc<RefCell<PlayerState>>, ended: bool) {
    let index = {
        let p = state.borrow();
        let shuffled = if p.settings.shuffle && p.library.tracks().len() > 1 {
            let current = p.library.current_index().unwrap_or(0);
            let mut candidate =
                gtk::glib::random_int_range(0, p.library.tracks().len() as i32 - 1) as usize;
            if candidate >= current {
                candidate += 1;
            }
            Some(candidate)
        } else {
            None
        };
        p.library.next_index(ended, p.settings.repeat(), shuffled)
    };
    if let Some(index) = index {
        select_and_play(state, index);
    } else if ended {
        let mut p = state.borrow_mut();
        p.playing = false;
        p.play_button.set_label("▶");
        p.status.set_text("FIM DA LISTA");
    }
}

fn format_time(seconds: u64) -> String {
    format!("{:02}:{:02}", seconds / 60, seconds % 60)
}

fn save_settings(state: &Rc<RefCell<PlayerState>>) -> Result<(), String> {
    let (store, settings) = {
        let p = state.borrow();
        (p.store.clone(), p.settings.clone())
    };
    if let Some(store) = store {
        store.save_settings(&settings)?;
    }
    Ok(())
}

fn save_all(state: &Rc<RefCell<PlayerState>>) -> Result<(), String> {
    let (store, snapshot, settings) = {
        let p = state.borrow();
        let tracks = p
            .library
            .tracks()
            .iter()
            .map(|path| path.to_string_lossy().into_owned())
            .collect::<Vec<_>>();
        let current_index = p.library.current_index().unwrap_or(0);
        let current_path = p
            .library
            .current_track()
            .map(|path| path.to_string_lossy().into_owned())
            .unwrap_or_default();
        let snapshot = SessionSnapshot {
            tracks,
            current_index,
            current_path,
            shuffle: p.settings.shuffle,
            repeat_enabled: p.settings.repeat_mode != 0,
            repeat_mode: p.settings.repeat_mode,
            theme: p.settings.theme_name.clone(),
            ..SessionSnapshot::default()
        };
        (p.store.clone(), snapshot, p.settings.clone())
    };
    if let Some(store) = store {
        store.save_session(&snapshot)?;
        store.save_settings(&settings)?;
    }
    Ok(())
}
