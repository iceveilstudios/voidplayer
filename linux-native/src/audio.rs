//! GStreamer-backed Linux audio output.
//!
//! The module is enabled only with the Cargo `desktop` feature so the
//! playlist/domain tests can run without GTK or GStreamer development packages.

use gst::prelude::*;

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum PlaybackEvent {
    EndOfStream,
    Error(String),
}

/// Owns one GStreamer playbin pipeline.
///
/// All methods are intended to be called from the GTK main thread. The UI
/// should poll `poll_event` periodically rather than blocking on the bus.
pub struct AudioPlayer {
    pipeline: gst::Element,
    bus: gst::Bus,
}

impl AudioPlayer {
    pub fn new() -> Result<Self, String> {
        gst::init().map_err(|error| format!("GStreamer initialization failed: {error}"))?;

        let pipeline = gst::ElementFactory::make("playbin")
            .build()
            .map_err(|error| format!("Could not create GStreamer playbin: {error}"))?;

        let bus = pipeline
            .bus()
            .ok_or_else(|| "GStreamer playbin did not expose a message bus".to_owned())?;

        Ok(Self { pipeline, bus })
    }

    /// Load a local-file or supported remote URI and preroll it paused.
    pub fn open_uri(&self, uri: &str) -> Result<(), String> {
        if uri.trim().is_empty() {
            return Err("Audio URI cannot be empty".to_owned());
        }

        self.set_state(gst::State::Null, "reset before opening")?;
        self.pipeline.set_property("uri", uri);
        self.set_state(gst::State::Paused, "opening audio URI")
    }

    pub fn play(&self) -> Result<(), String> {
        self.set_state(gst::State::Playing, "starting playback")
    }

    pub fn pause(&self) -> Result<(), String> {
        self.set_state(gst::State::Paused, "pausing playback")
    }

    /// Return the pipeline to READY while retaining the selected URI.
    pub fn stop(&self) -> Result<(), String> {
        self.set_state(gst::State::Ready, "stopping playback")
    }

    pub fn set_volume(&self, volume: f64) {
        let volume = if volume.is_finite() {
            volume.clamp(0.0, 1.0)
        } else {
            0.70
        };
        self.pipeline.set_property("volume", volume);
    }

    pub fn volume(&self) -> f64 {
        self.pipeline.property::<f64>("volume")
    }

    pub fn position_seconds(&self) -> Option<u64> {
        self.pipeline
            .query_position::<gst::ClockTime>()
            .map(|position| position.seconds())
    }

    pub fn duration_seconds(&self) -> Option<u64> {
        self.pipeline
            .query_duration::<gst::ClockTime>()
            .map(|duration| duration.seconds())
    }

    pub fn seek_seconds(&self, seconds: u64) -> Result<(), String> {
        self.pipeline
            .seek_simple(
                gst::SeekFlags::FLUSH | gst::SeekFlags::KEY_UNIT,
                gst::ClockTime::from_seconds(seconds),
            )
            .map_err(|error| format!("Could not seek playback: {error}"))
    }

    /// Read one pending terminal event without waiting.
    pub fn poll_event(&self) -> Option<PlaybackEvent> {
        let message = self.bus.timed_pop_filtered(
            gst::ClockTime::ZERO,
            &[gst::MessageType::Eos, gst::MessageType::Error],
        )?;

        match message.view() {
            gst::MessageView::Eos(..) => Some(PlaybackEvent::EndOfStream),
            gst::MessageView::Error(error) => {
                let detail = match error.debug() {
                    Some(debug) if !debug.is_empty() => {
                        format!("{} ({debug})", error.error())
                    }
                    _ => error.error().to_string(),
                };
                Some(PlaybackEvent::Error(detail))
            }
            _ => None,
        }
    }

    fn set_state(&self, state: gst::State, action: &str) -> Result<(), String> {
        self.pipeline
            .set_state(state)
            .map(|_| ())
            .map_err(|error| format!("GStreamer failed while {action}: {error}"))
    }
}
