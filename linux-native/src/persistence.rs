//! JSON persistence compatible with the existing VOID PLAYER session files.
//!
//! Linux data is stored under $XDG_DATA_HOME/Iceveil Studios/VOID Player,
//! falling back to ~/.local/share/Iceveil Studios/VOID Player.

use std::fs;
use std::io::Write;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};

use serde::{Deserialize, Serialize};

use crate::model::{PlayerSettings, SessionSnapshot};

const MAX_RECENT: usize = 50;
static TEMP_SEQUENCE: AtomicU64 = AtomicU64::new(0);

#[derive(Debug, Clone)]
pub struct DataStore {
    root: PathBuf,
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
struct RecentTracks {
    #[serde(default)]
    tracks: Vec<String>,
}

impl DataStore {
    /// Discover the standard per-user Linux data directory.
    pub fn discover() -> Result<Self, String> {
        let base = match std::env::var_os("XDG_DATA_HOME") {
            Some(value) if !value.is_empty() => PathBuf::from(value),
            _ => {
                let home = std::env::var_os("HOME")
                    .ok_or_else(|| "HOME is not set; cannot locate player data".to_owned())?;
                PathBuf::from(home).join(".local/share")
            }
        };

        Ok(Self::at(base.join("Iceveil Studios").join("VOID Player")))
    }

    /// Construct a store at an explicit path (also useful for isolated tests).
    pub fn at(root: impl Into<PathBuf>) -> Self {
        Self { root: root.into() }
    }

    pub fn root(&self) -> &Path {
        &self.root
    }

    pub fn load_settings(&self) -> Result<PlayerSettings, String> {
        let path = self.root.join("settings.json");
        if !path.exists() {
            return Ok(PlayerSettings::default());
        }

        let bytes = fs::read(&path)
            .map_err(|error| format!("Could not read {}: {error}", path.display()))?;
        let settings: PlayerSettings = serde_json::from_slice(&bytes)
            .map_err(|error| format!("Could not parse {}: {error}", path.display()))?;
        Ok(settings.normalized())
    }

    pub fn save_settings(&self, settings: &PlayerSettings) -> Result<(), String> {
        self.write_json("settings.json", &settings.clone().normalized())
    }

    pub fn load_session(&self) -> Result<Option<SessionSnapshot>, String> {
        let path = self.root.join("session.json");
        if !path.exists() {
            return Ok(None);
        }

        let bytes = fs::read(&path)
            .map_err(|error| format!("Could not read {}: {error}", path.display()))?;
        let mut session: SessionSnapshot = serde_json::from_slice(&bytes)
            .map_err(|error| format!("Could not parse {}: {error}", path.display()))?;

        session.tracks.retain(|track| Path::new(track).is_file());
        if session.tracks.is_empty() {
            return Ok(None);
        }
        session.current_index = session.current_index.min(session.tracks.len() - 1);
        if !session.current_path.is_empty()
            && !session
                .tracks
                .iter()
                .any(|track| track == &session.current_path)
        {
            session.current_path.clear();
        }

        Ok(Some(session.normalize()))
    }

    pub fn save_session(&self, session: &SessionSnapshot) -> Result<(), String> {
        let session = session.clone().normalize();
        if session.tracks.is_empty() {
            return self.clear_session();
        }
        self.write_json("session.json", &session)
    }

    pub fn clear_session(&self) -> Result<(), String> {
        let path = self.root.join("session.json");
        match fs::remove_file(&path) {
            Ok(()) => Ok(()),
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => Ok(()),
            Err(error) => Err(format!("Could not remove {}: {error}", path.display())),
        }
    }

    pub fn load_recent(&self) -> Result<Vec<String>, String> {
        let path = self.root.join("recent_tracks.json");
        if !path.exists() {
            return Ok(Vec::new());
        }

        let bytes = fs::read(&path)
            .map_err(|error| format!("Could not read {}: {error}", path.display()))?;
        let mut recent: RecentTracks = serde_json::from_slice(&bytes)
            .map_err(|error| format!("Could not parse {}: {error}", path.display()))?;
        recent.tracks = valid_unique_paths(recent.tracks);
        if recent.tracks.len() > MAX_RECENT {
            recent.tracks.drain(..recent.tracks.len() - MAX_RECENT);
        }
        Ok(recent.tracks)
    }

    /// Append recent tracks, moving duplicates to the newest position.
    pub fn save_recent<I, P>(&self, paths: I) -> Result<Vec<String>, String>
    where
        I: IntoIterator<Item = P>,
        P: AsRef<Path>,
    {
        let mut recent = self.load_recent()?;
        for path in paths {
            let path = path.as_ref();
            if !path.is_file() {
                continue;
            }
            let value = path.to_string_lossy().into_owned();
            recent.retain(|existing| existing != &value);
            recent.push(value);
        }
        if recent.len() > MAX_RECENT {
            recent.drain(..recent.len() - MAX_RECENT);
        }
        self.write_json(
            "recent_tracks.json",
            &RecentTracks {
                tracks: recent.clone(),
            },
        )?;
        Ok(recent)
    }

    fn write_json<T: Serialize>(&self, filename: &str, value: &T) -> Result<(), String> {
        fs::create_dir_all(&self.root)
            .map_err(|error| format!("Could not create {}: {error}", self.root.display()))?;
        let destination = self.root.join(filename);
        let sequence = TEMP_SEQUENCE.fetch_add(1, Ordering::Relaxed);
        let temporary = self.root.join(format!(
            ".{filename}.{}.{}.tmp",
            std::process::id(),
            sequence
        ));

        let bytes = serde_json::to_vec_pretty(value)
            .map_err(|error| format!("Could not encode {filename}: {error}"))?;
        let result = (|| {
            let mut file = fs::File::create(&temporary)?;
            file.write_all(&bytes)?;
            file.sync_all()?;
            fs::rename(&temporary, &destination)?;
            Ok::<(), std::io::Error>(())
        })();

        if let Err(error) = result {
            let _ = fs::remove_file(&temporary);
            return Err(format!("Could not save {}: {error}", destination.display()));
        }
        Ok(())
    }
}

fn valid_unique_paths(paths: Vec<String>) -> Vec<String> {
    let mut valid = Vec::new();
    for path in paths {
        if Path::new(&path).is_file() && !valid.contains(&path) {
            valid.push(path);
        }
    }
    valid
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::atomic::{AtomicU64, Ordering};

    static TEST_SEQUENCE: AtomicU64 = AtomicU64::new(0);

    fn test_store() -> (DataStore, PathBuf) {
        let root = std::env::temp_dir().join(format!(
            "void-player-persistence-{}-{}",
            std::process::id(),
            TEST_SEQUENCE.fetch_add(1, Ordering::Relaxed)
        ));
        let _ = fs::remove_dir_all(&root);
        (DataStore::at(&root), root)
    }

    fn make_track(root: &Path, name: &str) -> PathBuf {
        fs::create_dir_all(root).unwrap();
        let path = root.join(name);
        fs::write(&path, b"test audio placeholder").unwrap();
        path
    }

    #[test]
    fn settings_round_trip_keeps_legacy_json_keys_and_normalizes_values() {
        let (store, root) = test_store();
        let settings = PlayerSettings {
            theme_name: "dark-red".into(),
            volume: 0.42,
            shuffle: true,
            repeat_mode: 2,
        };
        store.save_settings(&settings).unwrap();
        let loaded = store.load_settings().unwrap();

        assert_eq!(loaded, settings);
        let json = fs::read_to_string(root.join("settings.json")).unwrap();
        assert!(json.contains("\"theme\""));
        assert!(!json.contains("\"theme_name\""));
        fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn session_round_trip_keeps_selected_track_by_path() {
        let (store, root) = test_store();
        let track_root = root.join("audio");
        let first = make_track(&track_root, "first.ogg");
        let second = make_track(&track_root, "second.ogg");
        let snapshot = SessionSnapshot {
            tracks: vec![
                first.to_string_lossy().into_owned(),
                second.to_string_lossy().into_owned(),
            ],
            current_index: 0,
            current_path: second.to_string_lossy().into_owned(),
            ..SessionSnapshot::default()
        };

        store.save_session(&snapshot).unwrap();
        let loaded = store.load_session().unwrap().unwrap();
        assert_eq!(loaded.current_index, 1);
        assert_eq!(loaded.current_path, second.to_string_lossy());
        fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn recent_tracks_are_deduplicated_and_oldest_entries_are_bounded() {
        let (store, root) = test_store();
        let track_root = root.join("audio");
        let paths: Vec<PathBuf> = (0..52)
            .map(|index| make_track(&track_root, &format!("{index:02}.ogg")))
            .collect();

        let recent = store.save_recent(paths.iter()).unwrap();
        assert_eq!(recent.len(), MAX_RECENT);
        assert_eq!(recent.first().unwrap(), &paths[2].to_string_lossy());
        let recent = store.save_recent([&paths[3]]).unwrap();
        assert_eq!(recent.len(), MAX_RECENT);
        assert_eq!(recent.last().unwrap(), &paths[3].to_string_lossy());
        fs::remove_dir_all(root).unwrap();
    }
}
