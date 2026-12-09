//! GTK4/libadwaita desktop shell for the Linux-native player.

use std::cell::RefCell;
use std::path::PathBuf;
use std::rc::Rc;

use adw::prelude::*;
use gtk::prelude::*;

use crate::audio::AudioPlayer;
use crate::library::Library;
use crate::model::{PlayerSettings, SessionSnapshot};
use crate::persistence::DataStore;

struct PlayerState {
    library: Library,
    audio: Option<AudioPlayer>,
    store: Option<DataStore>,
    settings: PlayerSettings,
    playlist: gtk::ListBox,
    status: gtk::Label,
}

pub fn run() {
    let application = adw::Application::builder()
        .application_id("com.iceveilstudios.VoidPlayer")
        .build();

    application.connect_activate(build_window);
    application.run();
}

fn build_window(application: &adw::Application) {
    let playlist = gtk::ListBox::new();
    playlist.set_selection_mode(gtk::SelectionMode::Single);
    playlist.add_css_class("boxed-list");

    let status = gtk::Label::new(Some("Pronto para reproduzir"));
    status.set_xalign(0.0);
    status.add_css_class("dim-label");

    let store = DataStore::discover().ok();
    let settings = store
        .as_ref()
        .and_then(|store| store.load_settings().ok())
        .unwrap_or_default()
        .normalized();

    let mut library = Library::new();
    let restored_session = store
        .as_ref()
        .and_then(|store| store.load_session().ok().flatten());
    if let Some(session) = restored_session.as_ref() {
        library.add(session.tracks.iter().map(PathBuf::from));
        library.set_current(session.current_index);
    }

    let audio = AudioPlayer::new().ok();
    if let Some(audio) = audio.as_ref() {
        audio.set_volume(settings.volume);
    }

    let state = Rc::new(RefCell::new(PlayerState {
        library,
        audio,
        store,
        settings: settings.clone(),
        playlist: playlist.clone(),
        status: status.clone(),
    }));

    let root = gtk::Box::new(gtk::Orientation::Vertical, 12);
    root.set_margin_top(12);
    root.set_margin_bottom(12);
    root.set_margin_start(12);
    root.set_margin_end(12);

    let header = adw::HeaderBar::new();
    header.set_title_widget(Some(&gtk::Label::new(Some("VOID PLAYER"))));

    let add_button = gtk::Button::with_label("Adicionar músicas");
    add_button.add_css_class("suggested-action");
    header.pack_end(&add_button);

    let search = gtk::SearchEntry::new();
    search.set_placeholder_text(Some("Buscar músicas..."));

    let scroller = gtk::ScrolledWindow::new();
    scroller.set_vexpand(true);
    scroller.set_child(Some(&playlist));

    let controls = gtk::Box::new(gtk::Orientation::Horizontal, 6);
    controls.set_halign(gtk::Align::Center);

    let previous_button = gtk::Button::with_label("Anterior");
    let play_button = gtk::Button::with_label("Reproduzir");
    play_button.add_css_class("suggested-action");
    let pause_button = gtk::Button::with_label("Pausar");
    let stop_button = gtk::Button::with_label("Parar");
    let next_button = gtk::Button::with_label("Próxima");
    let shuffle_button = gtk::ToggleButton::with_label("Aleatório");
    shuffle_button.set_active(settings.shuffle);
    let repeat_button = gtk::Button::with_label("Repetição: Desligada");
    let remove_button = gtk::Button::with_label("Remover");
    let clear_button = gtk::Button::with_label("Limpar fila");

    controls.append(&previous_button);
    controls.append(&play_button);
    controls.append(&pause_button);
    controls.append(&stop_button);
    controls.append(&next_button);
    controls.append(&shuffle_button);
    controls.append(&repeat_button);
    controls.append(&remove_button);
    controls.append(&clear_button);

    let volume_row = gtk::Box::new(gtk::Orientation::Horizontal, 8);
    volume_row.set_halign(gtk::Align::Center);
    let volume_label = gtk::Label::new(Some("Volume"));
    let volume = gtk::Scale::with_range(gtk::Orientation::Horizontal, 0.0, 1.0, 0.01);
    volume.set_value(settings.volume);
    volume.set_size_request(180, -1);
    volume.set_draw_value(false);
    volume_row.append(&volume_label);
    volume_row.append(&volume);

    root.append(&header);
    root.append(&search);
    root.append(&scroller);
    root.append(&controls);
    root.append(&volume_row);
    root.append(&status);

    let window = adw::ApplicationWindow::builder()
        .application(application)
        .title("VOID PLAYER")
        .default_width(760)
        .default_height(560)
        .content(&root)
        .build();

    rebuild_playlist(&state.borrow().library, &playlist, "");

    let state_for_add = state.clone();
    let parent_for_add = window.clone();
    add_button.connect_clicked(move |_| {
        // Use GTK's in-process chooser instead of FileChooserNative. The
        // native chooser may depend on an installed desktop portal backend,
        // which is not guaranteed on lightweight XFCE installations.
        let dialog = gtk::FileChooserDialog::new(
            Some("Adicionar músicas"),
            Some(&parent_for_add),
            gtk::FileChooserAction::Open,
            &[
                ("Cancelar", gtk::ResponseType::Cancel),
                ("Adicionar", gtk::ResponseType::Accept),
            ],
        );
        dialog.set_modal(true);
        dialog.set_select_multiple(true);

        let state_for_response = state_for_add.clone();
        dialog.connect_response(move |dialog, response| {
            if response == gtk::ResponseType::Accept {
                let files = dialog.files();
                let mut paths = Vec::<PathBuf>::new();

                for index in 0..files.n_items() {
                    if let Some(item) = files.item(index) {
                        if let Ok(file) = item.downcast::<gtk::gio::File>() {
                            if let Some(path) = file.path() {
                                paths.push(path);
                            }
                        }
                    }
                }

                let (added, library, playlist, status) = {
                    let mut player = state_for_response.borrow_mut();
                    let added = player.library.add(paths);
                    (
                        added,
                        player.library.clone(),
                        player.playlist.clone(),
                        player.status.clone(),
                    )
                };
                rebuild_playlist(&library, &playlist, "");
                status.set_text(&format!("{added} música(s) adicionada(s) à fila"));
                if let Err(error) = save_session(&state_for_response) {
                    status.set_text(&format!("Fila atualizada, mas não foi salva: {error}"));
                }
            }
            dialog.close();
        });
        dialog.show();
    });

    let state_for_selection = state.clone();
    playlist.connect_row_selected(move |_, row| {
        if let Some(row) = row {
            let index = row.widget_name().to_string().parse::<usize>().ok();
            if let Some(index) = index {
                let mut player = state_for_selection.borrow_mut();
                player.library.set_current(index);
                drop(player);
            } else {
                return;
            }
            let _ = save_session(&state_for_selection);
        }
    });

    let state_for_search = state.clone();
    let playlist_for_search = playlist.clone();
    search.connect_search_changed(move |entry| {
        let (library, playlist) = {
            let player = state_for_search.borrow();
            (player.library.clone(), playlist_for_search.clone())
        };
        rebuild_playlist(&library, &playlist, entry.text().as_str());
    });

    let state_for_remove = state.clone();
    remove_button.connect_clicked(move |_| {
        let selected = state_for_remove
            .borrow()
            .playlist
            .selected_row()
            .and_then(|row| row.widget_name().to_string().parse::<usize>().ok());
        if let Some(index) = selected {
            let (library, playlist, status) = {
                let mut player = state_for_remove.borrow_mut();
                player.library.remove(index);
                (
                    player.library.clone(),
                    player.playlist.clone(),
                    player.status.clone(),
                )
            };
            rebuild_playlist(&library, &playlist, "");
            let _ = save_session(&state_for_remove);
            status.set_text("Música removida da fila");
        }
    });

    let state_for_clear = state.clone();
    clear_button.connect_clicked(move |_| {
        let (audio, playlist, status) = {
            let mut player = state_for_clear.borrow_mut();
            player.library.clear();
            (
                player.audio.as_ref().map(|audio| audio.stop()),
                player.playlist.clone(),
                player.status.clone(),
            )
        };
        let _ = audio;
        rebuild_playlist(&Library::new(), &playlist, "");
        let _ = save_session(&state_for_clear);
        status.set_text("Fila limpa");
    });

    let state_for_shuffle = state.clone();
    shuffle_button.connect_toggled(move |button| {
        {
            let mut player = state_for_shuffle.borrow_mut();
            player.settings.shuffle = button.is_active();
        }
        let _ = save_settings(&state_for_shuffle);
        let _ = save_session(&state_for_shuffle);
    });

    let state_for_repeat = state.clone();
    repeat_button.connect_clicked(move |button| {
        let label = {
            let mut player = state_for_repeat.borrow_mut();
            player.settings.repeat_mode = (player.settings.repeat_mode + 1) % 3;
            match player.settings.repeat_mode {
                1 => "Repetição: Uma música",
                2 => "Repetição: Todas",
                _ => "Repetição: Desligada",
            }
        };
        button.set_label(label);
        let _ = save_settings(&state_for_repeat);
        let _ = save_session(&state_for_repeat);
    });
    repeat_button.set_label(match settings.repeat_mode {
        1 => "Repetição: Uma música",
        2 => "Repetição: Todas",
        _ => "Repetição: Desligada",
    });

    let state_for_play = state.clone();
    play_button.connect_clicked(move |_| play_current(&state_for_play));

    let state_for_pause = state.clone();
    pause_button.connect_clicked(move |_| {
        let player = state_for_pause.borrow();
        match player.audio.as_ref().map(AudioPlayer::pause) {
            Some(Ok(())) => player.status.set_text("Reprodução pausada"),
            Some(Err(error)) => player.status.set_text(&error),
            None => player.status.set_text("Backend de áudio indisponível"),
        }
    });

    let state_for_stop = state.clone();
    stop_button.connect_clicked(move |_| {
        let player = state_for_stop.borrow();
        match player.audio.as_ref().map(AudioPlayer::stop) {
            Some(Ok(())) => player.status.set_text("Reprodução parada"),
            Some(Err(error)) => player.status.set_text(&error),
            None => player.status.set_text("Backend de áudio indisponível"),
        }
    });

    let state_for_previous = state.clone();
    previous_button.connect_clicked(move |_| {
        let index = state_for_previous.borrow().library.previous_index();
        if let Some(index) = index {
            select_and_play(&state_for_previous, index);
        }
    });

    let state_for_next = state.clone();
    next_button.connect_clicked(move |_| {
        let index = {
            let player = state_for_next.borrow();
            let shuffled = if player.settings.shuffle && player.library.tracks().len() > 1 {
                let current = player.library.current_index().unwrap_or(0);
                let candidate =
                    gtk::glib::random_int_range(0, player.library.tracks().len() as i32 - 1)
                        as usize;
                Some(if candidate >= current {
                    candidate + 1
                } else {
                    candidate
                })
            } else {
                None
            };
            player
                .library
                .next_index(false, player.settings.repeat(), shuffled)
        };
        if let Some(index) = index {
            select_and_play(&state_for_next, index);
        }
    });

    let state_for_volume = state.clone();
    volume.connect_value_changed(move |scale| {
        {
            let mut player = state_for_volume.borrow_mut();
            player.settings.volume = scale.value();
            if let Some(audio) = player.audio.as_ref() {
                audio.set_volume(scale.value());
            }
        }
        let _ = save_settings(&state_for_volume);
    });

    let state_for_close = state.clone();
    window.connect_close_request(move |_| {
        let result = save_all(&state_for_close);
        if let Err(error) = result {
            let player = state_for_close.borrow();
            player
                .status
                .set_text(&format!("Erro ao salvar sessão: {error}"));
        }
        gtk::glib::Propagation::Proceed
    });

    if state.borrow().audio.is_none() {
        status.set_text("GStreamer indisponível: a interface abriu sem áudio");
    } else if restored_session.is_some() {
        status.set_text("Sessão anterior restaurada");
    } else if state.borrow().store.is_none() {
        status.set_text("Armazenamento de dados indisponível; sessão não será salva");
    }

    window.present();
}

fn rebuild_playlist(library: &Library, playlist: &gtk::ListBox, query: &str) {
    while let Some(child) = playlist.first_child() {
        playlist.remove(&child);
    }

    let query = query.trim().to_lowercase();
    for (index, path) in library.tracks().iter().enumerate() {
        let name = path.file_name().unwrap_or_default().to_string_lossy();
        if !query.is_empty()
            && !name.to_lowercase().contains(&query)
            && !path.to_string_lossy().to_lowercase().contains(&query)
        {
            continue;
        }
        let label = gtk::Label::new(Some(&name));
        label.set_xalign(0.0);
        label.set_margin_top(8);
        label.set_margin_bottom(8);
        label.set_margin_start(10);
        label.set_margin_end(10);

        let row = gtk::ListBoxRow::new();
        row.set_widget_name(&index.to_string());
        row.set_child(Some(&label));
        playlist.append(&row);
    }

    if let Some(index) = library.current_index() {
        let mut child = playlist.first_child();
        while let Some(widget) = child {
            if let Ok(row) = widget.clone().downcast::<gtk::ListBoxRow>() {
                if row.widget_name().as_str() == index.to_string() {
                    playlist.select_row(Some(&row));
                    break;
                }
            }
            child = widget.next_sibling();
        }
    }
}

fn select_and_play(state: &Rc<RefCell<PlayerState>>, index: usize) {
    let (library, playlist) = {
        let mut player = state.borrow_mut();
        player.library.set_current(index);
        (player.library.clone(), player.playlist.clone())
    };
    rebuild_playlist(&library, &playlist, "");
    let _ = save_session(state);
    play_current(state);
}

fn play_current(state: &Rc<RefCell<PlayerState>>) {
    let (path, status, store) = {
        let player = state.borrow();
        (
            player.library.current_track().map(PathBuf::from),
            player.status.clone(),
            player.store.clone(),
        )
    };
    let Some(path) = path else {
        status.set_text("Adicione uma música à fila primeiro");
        return;
    };

    let result = {
        let player = state.borrow();
        match player.audio.as_ref() {
            Some(audio) => {
                let uri = gtk::gio::File::for_path(&path).uri().to_string();
                audio.open_uri(&uri).and_then(|()| audio.play())
            }
            None => Err("Backend de áudio indisponível".to_owned()),
        }
    };

    if let Err(error) = result {
        status.set_text(&error);
        return;
    }

    status.set_text(&format!(
        "Reproduzindo: {}",
        path.file_name().unwrap_or_default().to_string_lossy()
    ));

    if let Some(store) = store {
        if let Err(error) = store.save_recent([&path]) {
            status.set_text(&format!("Reproduzindo; falha ao salvar histórico: {error}"));
        }
    }
    let _ = save_session(state);
}

fn save_session(state: &Rc<RefCell<PlayerState>>) -> Result<(), String> {
    let (store, snapshot) = {
        let player = state.borrow();
        let tracks = player
            .library
            .tracks()
            .iter()
            .map(|path| path.to_string_lossy().into_owned())
            .collect::<Vec<_>>();
        let current_index = player.library.current_index().unwrap_or(0);
        let current_path = player
            .library
            .current_track()
            .map(|path| path.to_string_lossy().into_owned())
            .unwrap_or_default();
        (
            player.store.clone(),
            SessionSnapshot {
                tracks,
                current_index,
                current_path,
                shuffle: player.settings.shuffle,
                repeat_enabled: player.settings.repeat_mode != 0,
                repeat_mode: player.settings.repeat_mode,
                theme: player.settings.theme_name.clone(),
                ..SessionSnapshot::default()
            },
        )
    };

    if let Some(store) = store {
        store.save_session(&snapshot)?;
    }
    Ok(())
}

fn save_settings(state: &Rc<RefCell<PlayerState>>) -> Result<(), String> {
    let (store, settings) = {
        let player = state.borrow();
        (player.store.clone(), player.settings.clone())
    };
    if let Some(store) = store {
        store.save_settings(&settings)?;
    }
    Ok(())
}

fn save_all(state: &Rc<RefCell<PlayerState>>) -> Result<(), String> {
    save_session(state)?;
    save_settings(state)
}
