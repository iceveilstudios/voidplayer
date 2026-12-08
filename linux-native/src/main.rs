fn main() {
    #[cfg(feature = "desktop")]
    void_player_linux::app::run();

    #[cfg(not(feature = "desktop"))]
    eprintln!("Build with --features desktop to run the GTK application.");
}
