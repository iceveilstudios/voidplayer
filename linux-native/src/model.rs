use serde::{Deserialize, Serialize};

/// Repeat behavior used by the existing VOID PLAYER interface.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum RepeatMode {
    #[default]
    Off,
    One,
    All,
}

impl RepeatMode {
    /// Preserve the numeric values used by the existing Lua session format.
    pub const fn as_legacy_value(self) -> u8 {
        match self {
            Self::Off => 0,
            Self::One => 1,
            Self::All => 2,
        }
    }
}

impl From<u8> for RepeatMode {
    fn from(value: u8) -> Self {
        match value {
            1 => Self::One,
            2 => Self::All,
            _ => Self::Off,
        }
    }
}

/// User preferences. Field names intentionally match the existing settings JSON.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
#[serde(default)]
pub struct PlayerSettings {
    #[serde(rename = "theme")]
    pub theme_name: String,
    pub volume: f64,
    pub shuffle: bool,
    pub repeat_mode: u8,
}

impl Default for PlayerSettings {
    fn default() -> Self {
        Self {
            theme_name: "dark-blue".to_owned(),
            volume: 0.70,
            shuffle: false,
            repeat_mode: 0,
        }
    }
}

impl PlayerSettings {
    pub fn normalized(mut self) -> Self {
        const THEMES: [&str; 4] = ["dark-blue", "dark-red", "light-blue", "light-red"];
        if !THEMES.contains(&self.theme_name.as_str()) {
            self.theme_name = "dark-blue".to_owned();
        }
        if !self.volume.is_finite() {
            self.volume = 0.70;
        }
        self.volume = self.volume.clamp(0.0, 1.0);
        self.repeat_mode = self.repeat_mode.min(2);
        self
    }

    pub fn repeat(&self) -> RepeatMode {
        self.repeat_mode.into()
    }
}

/// Session data keeps the existing JSON keys and zero-based current index.
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
#[serde(default)]
pub struct SessionSnapshot {
    pub schema_version: u32,
    pub tracks: Vec<String>,
    pub current_index: usize,
    pub current_path: String,
    pub shuffle: bool,
    #[serde(rename = "repeat")]
    pub repeat_enabled: bool,
    pub repeat_mode: u8,
    pub theme: String,
}

impl Default for SessionSnapshot {
    fn default() -> Self {
        Self {
            schema_version: 2,
            tracks: Vec::new(),
            current_index: 0,
            current_path: String::new(),
            shuffle: false,
            repeat_enabled: false,
            repeat_mode: 0,
            theme: "dark-blue".to_owned(),
        }
    }
}

impl SessionSnapshot {
    pub fn repeat(&self) -> RepeatMode {
        if self.repeat_mode <= 2 {
            self.repeat_mode.into()
        } else if self.repeat_enabled {
            RepeatMode::One
        } else {
            RepeatMode::Off
        }
    }

    pub fn normalize(mut self) -> Self {
        self.repeat_mode = self.repeat_mode.min(2);
        if self.repeat_mode == 0 && self.repeat_enabled {
            self.repeat_mode = 1;
        }
        self.repeat_enabled = self.repeat_mode != 0;
        if self.theme != "dark-blue"
            && self.theme != "dark-red"
            && self.theme != "light-blue"
            && self.theme != "light-red"
        {
            self.theme = "dark-blue".to_owned();
        }
        if self.tracks.is_empty() {
            self.current_index = 0;
            self.current_path.clear();
        } else {
            self.current_index = self.current_index.min(self.tracks.len() - 1);
            if !self.current_path.is_empty() {
                if let Some(index) = self
                    .tracks
                    .iter()
                    .position(|path| path == &self.current_path)
                {
                    self.current_index = index;
                } else {
                    self.current_path = self.tracks[self.current_index].clone();
                }
            } else {
                self.current_path = self.tracks[self.current_index].clone();
            }
        }
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn repeat_modes_keep_legacy_numeric_values() {
        assert_eq!(RepeatMode::Off.as_legacy_value(), 0);
        assert_eq!(RepeatMode::One.as_legacy_value(), 1);
        assert_eq!(RepeatMode::All.as_legacy_value(), 2);
        assert_eq!(RepeatMode::from(99), RepeatMode::Off);
    }

    #[test]
    fn settings_are_clamped_and_unknown_themes_fall_back() {
        let settings = PlayerSettings {
            theme_name: "unknown".to_owned(),
            volume: 4.0,
            shuffle: true,
            repeat_mode: 9,
        }
        .normalized();

        assert_eq!(settings.theme_name, "dark-blue");
        assert_eq!(settings.volume, 1.0);
        assert_eq!(settings.repeat_mode, 2);
        assert!(settings.shuffle);
    }

    #[test]
    fn session_normalization_preserves_the_current_track_by_path() {
        let session = SessionSnapshot {
            tracks: vec!["a.ogg".into(), "b.ogg".into()],
            current_index: 0,
            current_path: "b.ogg".into(),
            ..SessionSnapshot::default()
        }
        .normalize();

        assert_eq!(session.current_index, 1);
        assert_eq!(session.current_path, "b.ogg");
    }
}
