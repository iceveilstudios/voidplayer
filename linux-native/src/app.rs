//! Initial GTK4/libadwaita desktop shell for the Linux-native player.
//!
//! This first UI slice connects multi-file selection and queue navigation to
//! the platform-independent library and the GStreamer playback backend.

use std::cell::RefCell;
use std::path::PathBuf;
use std::rc::Rc;

use adw::prelude::*;
use gtk::prelude::*;

use crate::audio::AudioPlayer;
use crate::library::Library;

struct PlayerState {
    library: Library,
    audio: Option<AudioPlayer>,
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

    let audio = AudioPlayer::new().ok();
    let state = Rc::new(RefCell::new(PlayerState {
        library: Library::new(),
        audio,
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

    controls.append(&previous_button);
    controls.append(&play_button);
    controls.append(&pause_button);
    controls.append(&stop_button);
    controls.append(&next_button);

    let volume_row = gtk::Box::new(gtk::Orientation::Horizontal, 8);
    volume_row.set_halign(gtk::Align::Center);
    let volume_label = gtk::Label::new(Some("Volume"));
    let volume = gtk::Scale::with_range(gtk::Orientation::Horizontal, 0.0, 1.0, 0.01);
    volume.set_value(0.70);
    volume.set_size_request(180, -1);
    volume.set_draw_value(false);
    volume_row.append(&volume_label);
    volume_row.append(&volume);

    root.append(&header);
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

    let state_for_add = state.clone();
    let parent_for_add = window.clone();
    add_button.connect_clicked(move |_| {
        let dialog = gtk::FileChooserNative::new(
            Some("Adicionar músicas"),
            Some(&parent_for_add),
            gtk::FileChooserAction::Open,
            Some("Adicionar"),
            Some("Cancelar"),
        );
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
                rebuild_playlist(&library, &playlist);
                status.set_text(&format!(
                    "{added} música(s) adicionada(s) à fila"
                ));
            }
            dialog.destroy();
        });
        dialog.show();
    });

    let state_for_selection = state.clone();
    playlist.connect_row_selected(move |_, row| {
        if let Some(row) = row {
            let mut player = state_for_selection.borrow_mut();
            player.library.set_current(row.index() as usize);
        }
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
            player.library.next_index(false, crate::model::RepeatMode::Off, None)
        };
        if let Some(index) = index {
            select_and_play(&state_for_next, index);
        }
    });

    let state_for_volume = state.clone();
    volume.connect_value_changed(move |scale| {
        let player = state_for_volume.borrow();
        if let Some(audio) = player.audio.as_ref() {
            audio.set_volume(scale.value());
        }
    });

    if state.borrow().audio.is_none() {
        state
            .borrow()
            .status
            .set_text("GStreamer indisponível: a interface abriu sem áudio");
    }

    window.present();
}

fn rebuild_playlist(library: &Library, playlist: &gtk::ListBox) {
    while let Some(child) = playlist.first_child() {
        playlist.remove(&child);
    }

    for path in library.tracks() {
        let label = gtk::Label::new(Some(
            &path
                .file_name()
                .unwrap_or_default()
                .to_string_lossy(),
        ));
        label.set_xalign(0.0);
        label.set_margin_top(8);
        label.set_margin_bottom(8);
        label.set_margin_start(10);
        label.set_margin_end(10);

        let row = gtk::ListBoxRow::new();
        row.set_child(Some(&label));
        playlist.append(&row);
    }

    if let Some(index) = library.current_index() {
        if let Some(row) = playlist.row_at_index(index as i32) {
            playlist.select_row(Some(&row));
        }
    }
}

fn select_and_play(state: &Rc<RefCell<PlayerState>>, index: usize) {
    let (library, playlist) = {
        let mut player = state.borrow_mut();
        player.library.set_current(index);
        (player.library.clone(), player.playlist.clone())
    };
    rebuild_playlist(&library, &playlist);
    play_current(state);
}

fn play_current(state: &Rc<RefCell<PlayerState>>) {
    let player = state.borrow();
    let Some(path) = player.library.current_track().map(PathBuf::from) else {
        player.status.set_text("Adicione uma música à fila primeiro");
        return;
    };
    let Some(audio) = player.audio.as_ref() else {
        player.status.set_text("Backend de áudio indisponível");
        return;
    };

    let uri = gtk::gio::File::for_path(&path).uri().to_string();
    if let Err(error) = audio.open_uri(&uri).and_then(|()| audio.play()) {
        player.status.set_text(&error);
        return;
    }

    player.status.set_text(&format!(
        "Reproduzindo: {}",
        path.file_name().unwrap_or_default().to_string_lossy()
    ));
}
