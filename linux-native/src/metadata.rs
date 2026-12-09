//! Read embedded audio tags and cover art for the native Linux interface.

use std::path::Path;

use lofty::prelude::*;
use lofty::probe::Probe;

#[derive(Debug, Clone, Default)]
pub struct TrackMetadata {
    pub title: String,
    pub artist: String,
    pub album: String,
    pub artwork: Option<Vec<u8>>,
}

pub fn read_track(path: &Path) -> TrackMetadata {
    let fallback = path
        .file_stem()
        .unwrap_or_default()
        .to_string_lossy()
        .to_string();
    let mut result = TrackMetadata {
        title: fallback,
        artist: "artista desconhecido".to_owned(),
        album: "álbum desconhecido".to_owned(),
        artwork: None,
    };

    let Ok(tagged) = Probe::open(path).and_then(|probe| probe.read()) else {
        return result;
    };
    let Some(tag) = tagged.primary_tag().or_else(|| tagged.first_tag()) else {
        return result;
    };

    if let Some(value) = tag.get_string(&ItemKey::TrackTitle) {
        if !value.trim().is_empty() {
            result.title = value.to_owned();
        }
    }
    if let Some(value) = tag.get_string(&ItemKey::TrackArtist) {
        if !value.trim().is_empty() {
            result.artist = value.to_owned();
        }
    }
    if let Some(value) = tag.get_string(&ItemKey::AlbumTitle) {
        if !value.trim().is_empty() {
            result.album = value.to_owned();
        }
    }
    result.artwork = tag
        .pictures()
        .first()
        .map(|picture| picture.data().to_vec());
    result
}
