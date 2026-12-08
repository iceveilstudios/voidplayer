use std::{cell::Cell, rc::Rc};

use adw::prelude::*;
use gtk::prelude::*;

use crate::player;

pub fn build_main_window(app: &adw::Application) {
    let window = adw::ApplicationWindow::builder()
        .application(app)
        .title("VOID PLAYER — Rust Experiment")
        .default_width(720)
        .default_height(460)
        .build();

    let pipeline = player::create_player();
    let has_track = Rc::new(Cell::new(false));
    let is_playing = Rc::new(Cell::new(false));

    let layout = gtk::Box::new(gtk::Orientation::Vertical, 16);
    layout.set_margin_top(18);
    layout.set_margin_bottom(18);
    layout.set_margin_start(18);
    layout.set_margin_end(18);

    let header = adw::HeaderBar::new();
    header.set_title_widget(Some(&gtk::Label::new(Some("VOID PLAYER"))));

    let open_button = gtk::Button::with_label("Abrir arquivo");
    open_button.add_css_class("suggested-action");
    header.pack_start(&open_button);

    let title = gtk::Label::new(Some("Nenhuma música selecionada"));
    title.add_css_class("title-2");
    title.set_wrap(true);
    title.set_justify(gtk::Justification::Center);

    let subtitle = gtk::Label::new(Some("Protótipo experimental em Rust · Linux"));
    subtitle.add_css_class("dim-label");

    let controls = gtk::Box::new(gtk::Orientation::Horizontal, 10);
    controls.set_halign(gtk::Align::Center);

    let play_button = gtk::Button::with_label("Reproduzir");
    let stop_button = gtk::Button::with_label("Parar");
    controls.append(&play_button);
    controls.append(&stop_button);

    let volume_label = gtk::Label::new(Some("Volume"));
    let volume = gtk::Scale::with_range(gtk::Orientation::Horizontal, 0.0, 1.0, 0.01);
    volume.set_value(0.75);
    volume.set_hexpand(true);
    volume.set_draw_value(true);
    volume.set_value_pos(gtk::PositionType::Right);

    let volume_row = gtk::Box::new(gtk::Orientation::Horizontal, 12);
    volume_row.append(&volume_label);
    volume_row.append(&volume);

    let status = gtk::Label::new(Some("Pronto para abrir um arquivo de áudio."));
    status.add_css_class("dim-label");
    status.set_wrap(true);

    layout.append(&title);
    layout.append(&subtitle);
    layout.append(&gtk::Separator::new(gtk::Orientation::Horizontal));
    layout.append(&controls);
    layout.append(&volume_row);
    layout.append(&status);

    let root = gtk::Box::new(gtk::Orientation::Vertical, 0);
    root.append(&header);
    root.append(&layout);
    window.set_content(Some(&root));

    let player_for_open = pipeline.clone();
    let title_for_open = title.clone();
    let status_for_open = status.clone();
    let has_track_for_open = has_track.clone();
    let is_playing_for_open = is_playing.clone();
    let window_for_open = window.clone();

    open_button.connect_clicked(move |_| {
        // Use a GTK-managed dialog instead of FileChooserNative.
        // Native dialogs may be routed through xdg-desktop-portal; on some
        // XFCE setups that portal backend cancels directory enumeration.
        let chooser = gtk::FileChooserDialog::new(
            Some("Abrir arquivo de áudio"),
            Some(&window_for_open),
            gtk::FileChooserAction::Open,
            &[
                ("Cancelar", gtk::ResponseType::Cancel),
                ("Abrir", gtk::ResponseType::Accept),
            ],
        );
        chooser.set_modal(true);

        let player = player_for_open.clone();
        let title = title_for_open.clone();
        let status = status_for_open.clone();
        let has_track = has_track_for_open.clone();
        let is_playing = is_playing_for_open.clone();

        chooser.connect_response(move |dialog, response| {
            if response == gtk::ResponseType::Accept {
                if let Some(file) = dialog.file() {
                    let uri = file.uri().to_string();
                    match player::open(&player, &uri) {
                            Ok(()) => match player::play(&player) {
                                Ok(()) => {
                                    let name = file
                                        .basename()
                                        .map(|value| value.to_string_lossy().into_owned())
                                        .unwrap_or_else(|| "Arquivo de áudio".to_string());
                                    title.set_label(&name);
                                    status.set_label("Reproduzindo.");
                                    has_track.set(true);
                                    is_playing.set(true);
                                }
                                Err(error) => {
                                    status.set_label(&format!("Falha ao iniciar reprodução: {error}"));
                                }
                        },
                        Err(error) => {
                            status.set_label(&format!("Falha ao abrir arquivo: {error}"));
                        }
                    }
                }
            }
        });

        chooser.show();
    });

    let player_for_play = pipeline.clone();
    let status_for_play = status.clone();
    let has_track_for_play = has_track.clone();
    let is_playing_for_play = is_playing.clone();
    let play_button_for_play = play_button.clone();

    play_button.connect_clicked(move |_| {
        if !has_track_for_play.get() {
            status_for_play.set_label("Primeiro, abra um arquivo de áudio.");
            return;
        }

        let result = if is_playing_for_play.get() {
            player::pause(&player_for_play)
        } else {
            player::play(&player_for_play)
        };

        match result {
            Ok(()) => {
                let now_playing = !is_playing_for_play.get();
                is_playing_for_play.set(now_playing);
                play_button_for_play.set_label(if now_playing { "Pausar" } else { "Reproduzir" });
                status_for_play.set_label(if now_playing { "Reproduzindo." } else { "Pausado." });
            }
            Err(error) => status_for_play.set_label(&format!("Erro no controle de reprodução: {error}")),
        }
    });

    let player_for_stop = pipeline.clone();
    let status_for_stop = status.clone();
    let has_track_for_stop = has_track.clone();
    let is_playing_for_stop = is_playing.clone();
    let play_button_for_stop = play_button.clone();

    stop_button.connect_clicked(move |_| {
        match player::stop(&player_for_stop) {
            Ok(()) => {
                has_track_for_stop.set(false);
                is_playing_for_stop.set(false);
                play_button_for_stop.set_label("Reproduzir");
                status_for_stop.set_label("Reprodução parada.");
            }
            Err(error) => status_for_stop.set_label(&format!("Erro ao parar: {error}")),
        }
    });

    let player_for_volume = pipeline.clone();
    volume.connect_value_changed(move |scale| {
        player::set_volume(&player_for_volume, scale.value());
    });

    window.present();
}
