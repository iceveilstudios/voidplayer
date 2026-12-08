use std::path::{Path, PathBuf};

use crate::model::RepeatMode;

/// Playlist state independent from the desktop toolkit and audio backend.
///
/// Indices are zero-based internally. Paths are retained as supplied so
/// existing session entries are not silently rewritten.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct Library {
    tracks: Vec<PathBuf>,
    current: Option<usize>,
}

impl Library {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn tracks(&self) -> &[PathBuf] {
        &self.tracks
    }

    pub fn current_index(&self) -> Option<usize> {
        self.current
    }

    pub fn current_track(&self) -> Option<&Path> {
        self.current
            .and_then(|index| self.tracks.get(index).map(PathBuf::as_path))
    }

    /// Add tracks without duplicates, preserving their original order.
    pub fn add<I>(&mut self, paths: I) -> usize
    where
        I: IntoIterator<Item = PathBuf>,
    {
        let mut added = 0;
        for path in paths {
            if path.as_os_str().is_empty() || self.tracks.contains(&path) {
                continue;
            }
            self.tracks.push(path);
            added += 1;
        }
        if self.current.is_none() && !self.tracks.is_empty() {
            self.current = Some(0);
        }
        added
    }

    pub fn set_current(&mut self, index: usize) -> bool {
        if index >= self.tracks.len() {
            return false;
        }
        self.current = Some(index);
        true
    }

    /// Remove one zero-based entry and keep the selected item stable where possible.
    pub fn remove(&mut self, index: usize) -> Option<PathBuf> {
        if index >= self.tracks.len() {
            return None;
        }

        let removed = self.tracks.remove(index);
        self.current = match self.current {
            None if self.tracks.is_empty() => None,
            None => Some(0),
            Some(_) if self.tracks.is_empty() => None,
            Some(current) if current > index => Some(current - 1),
            Some(current) if current == index => Some(index.min(self.tracks.len() - 1)),
            Some(current) => Some(current),
        };
        Some(removed)
    }

    pub fn clear(&mut self) {
        self.tracks.clear();
        self.current = None;
    }

    /// Case-insensitive search over both filename and full path.
    pub fn search(&self, query: &str) -> Vec<usize> {
        let query = query.trim().to_lowercase();
        self.tracks
            .iter()
            .enumerate()
            .filter_map(|(index, path)| {
                let full = path.to_string_lossy().to_lowercase();
                let name = path
                    .file_name()
                    .unwrap_or_default()
                    .to_string_lossy()
                    .to_lowercase();
                (query.is_empty() || name.contains(&query) || full.contains(&query))
                    .then_some(index)
            })
            .collect()
    }

    /// Calculate the next sequential selection. Shuffle selection is supplied
    /// by the playback layer so this core remains deterministic and testable.
    pub fn next_index(
        &self,
        ended: bool,
        repeat: RepeatMode,
        shuffled_index: Option<usize>,
    ) -> Option<usize> {
        let current = self.current?;
        if ended && repeat == RepeatMode::One {
            return Some(current);
        }
        if let Some(index) = shuffled_index {
            return (index < self.tracks.len()).then_some(index);
        }
        if current + 1 < self.tracks.len() {
            return Some(current + 1);
        }
        (repeat == RepeatMode::All).then_some(0)
    }

    pub fn previous_index(&self) -> Option<usize> {
        self.current
            .filter(|index| *index > 0)
            .map(|index| index - 1)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn path(value: &str) -> PathBuf {
        PathBuf::from(value)
    }

    #[test]
    fn add_ignores_duplicates_and_selects_first_track() {
        let mut library = Library::new();
        assert_eq!(
            library.add([path("a.ogg"), path("a.ogg"), path("b.ogg")]),
            2
        );
        assert_eq!(library.current_index(), Some(0));
        assert_eq!(library.tracks().len(), 2);
    }

    #[test]
    fn removing_current_track_selects_the_next_available_entry() {
        let mut library = Library::new();
        library.add([path("a.ogg"), path("b.ogg"), path("c.ogg")]);
        library.set_current(1);

        assert_eq!(library.remove(1), Some(path("b.ogg")));
        assert_eq!(library.current_track(), Some(Path::new("c.ogg")));
    }

    #[test]
    fn search_matches_filename_and_path_without_case_sensitivity() {
        let mut library = Library::new();
        library.add([
            path("/music/Boards of Canada.ogg"),
            path("/audio/ambient.wav"),
        ]);

        assert_eq!(library.search("BOARDS"), vec![0]);
        assert_eq!(library.search("ambient"), vec![1]);
        assert_eq!(library.search(""), vec![0, 1]);
    }

    #[test]
    fn repeat_all_wraps_and_repeat_one_restarts_only_when_track_ends() {
        let mut library = Library::new();
        library.add([path("a.ogg"), path("b.ogg")]);
        library.set_current(1);

        assert_eq!(library.next_index(true, RepeatMode::All, None), Some(0));
        assert_eq!(library.next_index(true, RepeatMode::One, None), Some(1));
        assert_eq!(library.next_index(false, RepeatMode::One, None), None);
    }
}
