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

const PRESETS: [Preset; 6] = [
    Preset {
        name: "Khối",
        vietnamese: icon("V", AUTOMATIC, false),
        english: icon("E", "", true),
    },
    Preset {
        name: "Chữ",
        vietnamese: icon("V", "", false),
        english: icon("E", "", false),
    },
    Preset {
        name: "Viền",
        vietnamese: icon("VN", "", true),
        english: icon("EN", "", true),
    },
    Preset {
        name: "Màu",
        vietnamese: icon("V", "#D32F2F", false),
        english: icon("E", "#1976D2", false),
    },
    Preset {
        name: "Phím",
        vietnamese: icon("V", key_sign::RED, false),
        english: icon("E", key_sign::BLUE, false),
    },
    Preset {
        name: "Cờ",
        vietnamese: icon("🇻🇳", "", false),
        english: icon("🇬🇧", "", false),
    },
];

/// Windows has no pictures for flags.
pub fn presets(platform: Platform) -> &'static [Preset] {
    if platform == Platform::Mac {
        &PRESETS
    } else {
        &PRESETS[..5]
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
