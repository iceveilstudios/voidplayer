//! Linux-native domain layer for VOID PLAYER.
//!
//! The playlist and settings model can be tested without desktop libraries.
//! Enable the `desktop` Cargo feature for GTK/libadwaita and GStreamer.

pub mod library;
pub mod model;
pub mod persistence;
pub mod metadata;

#[cfg(feature = "desktop")]
pub mod app;

#[cfg(feature = "desktop")]
pub mod audio;
