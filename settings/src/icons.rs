//! The ready-made pairs of menu bar icons.

use serde_json::{Value, json};
use vkey_core::key_sign;

use crate::platform::Platform;

/// A background that takes the colour of the bar.
pub const AUTOMATIC: &str = "auto";

#[derive(Clone, Copy)]
pub struct Icon {
    pub value: &'static str,
    pub background: &'static str,
    pub outline: bool,
}

pub struct Preset {
    pub name: &'static str,
    pub vietnamese: Icon,
    pub english: Icon,
}

const fn icon(value: &'static str, background: &'static str, outline: bool) -> Icon {
    Icon {
        value,
        background,
        outline,
    }
}

const fn preset(name: &'static str, vietnamese: Icon, english: Icon) -> Preset {
    Preset {
        name,
        vietnamese,
        english,
    }
}

const KEYS: Preset = preset(
    "Phím",
    icon("V", key_sign::RED, false),
    icon("E", key_sign::BLUE, false),
);
const BLOCK: Preset = preset("Khối", icon("V", AUTOMATIC, false), icon("E", "", true));
const LETTERS: Preset = preset("Chữ", icon("V", "", false), icon("E", "", false));
const OUTLINE: Preset = preset("Viền", icon("VN", "", true), icon("EN", "", true));
const COLOURED: Preset = preset(
    "Màu",
    icon("V", "#D32F2F", false),
    icon("E", "#1976D2", false),
);
const FLAGS: Preset = preset("Cờ", icon("🇻🇳", "", false), icon("🇬🇧", "", false));

/// Each system's own start comes first. Windows has no pictures for flags.
pub fn presets(platform: Platform) -> &'static [Preset] {
    match platform {
        Platform::Mac => &[BLOCK, KEYS, LETTERS, OUTLINE, COLOURED, FLAGS],
        Platform::Windows => &[KEYS, BLOCK, LETTERS, OUTLINE, COLOURED],
    }
}

impl Icon {
    pub fn is_flag(self) -> bool {
        !self.value.is_ascii()
    }

    fn json(self) -> Value {
        json!({"kind": "text", "value": self.value, "foreground": "", "background": self.background, "outline": self.outline})
    }
}

impl Preset {
    pub fn json(&self) -> Value {
        json!({"vietnamese": self.vietnamese.json(), "english": self.english.json()})
    }
}
