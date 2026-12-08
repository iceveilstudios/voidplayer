use gst::prelude::*;

pub fn create_player() -> gst::Element {
    gst::ElementFactory::make("playbin")
        .build()
        .expect("Não foi possível criar o player GStreamer (playbin)")
}

pub fn open(player: &gst::Element, uri: &str) -> Result<(), gst::StateChangeError> {
    player.set_state(gst::State::Null)?;
    player.set_property("uri", uri);
    Ok(())
}

pub fn play(player: &gst::Element) -> Result<(), gst::StateChangeError> {
    player.set_state(gst::State::Playing).map(|_| ())
}

pub fn pause(player: &gst::Element) -> Result<(), gst::StateChangeError> {
    player.set_state(gst::State::Paused).map(|_| ())
}

pub fn stop(player: &gst::Element) -> Result<(), gst::StateChangeError> {
    player.set_state(gst::State::Ready).map(|_| ())
}

pub fn set_volume(player: &gst::Element, volume: f64) {
    player.set_property("volume", volume.clamp(0.0, 1.0));
}
