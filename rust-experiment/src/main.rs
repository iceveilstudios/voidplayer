mod player;
mod ui;

use adw::prelude::*;
use gtk::prelude::*;

fn main() {
    if let Err(error) = gst::init() {
        eprintln!("Não foi possível inicializar o GStreamer: {error}");
        std::process::exit(1);
    }

    let app = adw::Application::builder()
        .application_id("studio.iceveil.VoidPlayerRustExperiment")
        .build();

    app.connect_activate(|app| {
        ui::build_main_window(app);
    });

    app.run();
}
