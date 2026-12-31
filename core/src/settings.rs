//! Everything the user can change, kept in one JSON file.

use crate::hotkey::Hotkey;
use crate::key_sign;
use crate::macros::Table;
use crate::method::Method;
use serde::{Deserialize, Serialize};
use serde_json::{Map, Value};
use std::collections::BTreeMap;
use std::path::{Path, PathBuf};
use std::{fs, io, io::Write};

#[derive(Clone, Debug, Serialize, Deserialize)]
#[serde(default)]
pub struct Settings {
    pub method: Method,
    pub modern_tone: bool,
    pub free_marking: bool,
    /// Marks go only on what can be a Vietnamese word.
    pub spell_check: bool,
    /// Puts back the typed keys when a finished word isn't Vietnamese. Needs `spell_check`.
    pub restore_misspelt: bool,
    /// Also puts back common English words that Telex changed. Needs `restore_misspelt`.
    pub restore_english: bool,
    /// Turns the word being typed back into its keys, empty when there is none. The app gets the
    /// keys of the shortcut only when there is nothing to undo.
    pub undo_hotkey: String,
    /// Allows first consonants such as `f`, `z`, `dz` and `kr`.
    pub foreign_initials: bool,
    /// Telex `w` alone types `ư`.
    pub telex_w: bool,
    /// Telex `[` and `]` type `ơ` and `ư`.
    pub telex_brackets: bool,
    /// Starts each sentence with a capital, in Vietnamese.
    pub auto_capital: bool,
    /// Changes to Vietnamese after a word that is clearly Vietnamese was typed in English.
    pub auto_switch: bool,
    /// The mode of an app that has no rule yet.
    pub start_vietnamese: bool,
    pub per_app_memory: bool,
    /// Keyed by lowercase bundle ID on macOS and executable name on Windows.
    pub apps: BTreeMap<String, AppRule>,
    pub macros_enabled: bool,
    pub macros_in_english: bool,
    pub macros: Table,
    pub switch_hotkey: String,
    /// A second shortcut for the same thing, empty when there is none.
    pub switch_hotkey_2: String,
    /// A sound when the user switches the language.
    pub switch_sound: bool,
    pub start_at_login: bool,
    /// macOS only: a lock on the menu bar icon while another app locks the keyboard.
    pub lock_badge: bool,
    /// The shell writes what it does, but never what is typed, to a log file.
    pub debug_log: bool,
    /// Looks for a newer version when the menu opens, at most once a day.
    pub check_updates: bool,
    pub icon: Icon,
}

const CHECK_UPDATES_BY_DEFAULT: bool = false;

impl Default for Settings {
    fn default() -> Self {
        Settings {
            method: Method::Telex,
            modern_tone: true,
            free_marking: true,
            spell_check: true,
            restore_misspelt: true,
            restore_english: true,
            undo_hotkey: String::new(),
            foreign_initials: false,
            telex_w: true,
            telex_brackets: false,
            auto_capital: false,
            auto_switch: false,
            start_vietnamese: true,
            per_app_memory: true,
            apps: BTreeMap::new(),
            macros_enabled: true,
            macros_in_english: true,
            macros: Table::new(),
            switch_hotkey: "ctrl+shift".into(),
            switch_hotkey_2: String::new(),
            switch_sound: false,
            start_at_login: true,
            lock_badge: true,
            debug_log: false,
            check_updates: CHECK_UPDATES_BY_DEFAULT,
            icon: Icon::default(),
        }
    }
}

#[derive(Clone, Debug, Default, Serialize, Deserialize)]
#[serde(default)]
pub struct AppRule {
    /// Empty when the app only has an output rule.
    pub vietnamese: Option<bool>,
    /// Switching no longer changes what is remembered for this app. With English remembered,
    /// `auto_switch` leaves the app alone.
    pub pinned: bool,
    pub output: Output,
    /// Pause between simulated keys, for apps that lose them when they come at once.
    pub delay_ms: u32,
    /// Empty uses the method of the settings.
    pub method: Option<Method>,
    /// Leaves this app out of `auto_capital`.
    pub no_capitals: bool,
}

/// Longer pauses would leave the typing behind the typist.
const MAX_DELAY_MS: u32 = 100;

/// How a changed word is put into the app.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Output {
    /// `Guard` in browsers, `Backspace` elsewhere.
    #[default]
    Auto,
    Backspace,
    /// Types an invisible character first, so a selected suggestion is replaced and not the letter.
    Guard,
    /// Selects the letters with Shift+Left and types over them.
    Select,
}

#[derive(Clone, Debug, Serialize, Deserialize)]
#[serde(default)]
pub struct Icon {
    pub vietnamese: IconStyle,
    pub english: IconStyle,
}

impl Default for Icon {
    /// The sign everyone starts with: each system's own look.
    fn default() -> Self {
        if cfg!(target_os = "macos") {
            Icon::block()
        } else {
            Icon::keys()
        }
    }
}

impl Icon {
    /// A filled box with a V and an outlined one with an E, in the menu bar's colour.
    pub fn block() -> Self {
        Icon {
            vietnamese: IconStyle {
                value: "V".into(),
                background: "auto".into(),
                ..IconStyle::default()
            },
            english: IconStyle {
                value: "E".into(),
                outline: true,
                ..IconStyle::default()
            },
        }
    }

    /// The red key with a V and the blue one with an E.
    pub fn keys() -> Self {
        let key = |value: &str, background: &str| IconStyle {
            value: value.into(),
            background: background.into(),
            ..IconStyle::default()
        };
        Icon {
            vietnamese: key("V", key_sign::RED),
            english: key("E", key_sign::BLUE),
        }
    }
}

#[derive(Clone, Debug, Default, Serialize, Deserialize)]
#[serde(default)]
pub struct IconStyle {
    pub kind: IconKind,
    /// The text, the SF Symbol name (macOS) or the picture itself: see `picture`.
    pub value: String,
    /// `#RRGGBB`; empty follows the menu bar or taskbar. A picture keeps its own colours when this
    /// is empty, and takes the bar's with `auto`.
    pub foreground: String,
    /// `#RRGGBB`; empty draws no box behind the icon; `auto` draws one in the colour of the menu
    /// bar's or taskbar's own icons and cuts the icon out of it; `key-red` and `key-blue` draw a
    /// keyboard key with the content on it.
    pub background: String,
    pub outline: bool,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum IconKind {
    #[default]
    Text,
    Symbol,
    Image,
}

impl Settings {
    /// Reads a value such as `["icon", "vietnamese", "value"]`.
    pub fn get(&self, path: &[&str]) -> Option<Value> {
        let mut value = self.to_value();
        for key in path {
            value = value.as_object_mut()?.remove(*key)?;
        }
        Some(value)
    }

    /// Returns a copy with one value changed. `null` removes an app or a macro.
    pub fn with(&self, path: &[&str], new: Value) -> Result<Settings, String> {
        let Some((last, parents)) = path.split_last() else {
            return Err("thiếu tên của thiết lập".into());
        };
        let mut root = self.to_value();
        let mut node = &mut root;
        for key in parents {
            let object = node
                .as_object_mut()
                .ok_or_else(|| format!("'{key}' has no parent object"))?;
            node = object
                .entry(*key)
                .or_insert_with(|| Value::Object(Map::new()));
        }
        let object = node
            .as_object_mut()
            .ok_or_else(|| format!("'{last}' has no parent object"))?;
        if new.is_null() {
            object.remove(*last)
        } else {
            object.insert((*last).to_owned(), new)
        };
        Settings::checked(root)
    }

    pub(crate) fn checked(value: Value) -> Result<Settings, String> {
        // serde would also fill the settings from a list.
        if !value.is_object() {
            return Err("đây không phải là tệp cài đặt của bộ gõ này".into());
        }
        let settings = Settings::deserialize(&value).map_err(|e| e.to_string())?;
        if let Some(key) = unknown_key(&value, &settings.to_value()) {
            return Err(format!("thiết lập lạ '{key}'"));
        }
        settings.validate()?;
        Ok(settings)
    }

    fn validate(&self) -> Result<(), String> {
        if self.apps.values().any(|rule| rule.delay_ms > MAX_DELAY_MS) {
            return Err(format!("thời gian nghỉ tối đa là {MAX_DELAY_MS} ms"));
        }
        let undo = Hotkey::parse(&self.undo_hotkey)?;
        for text in [&self.switch_hotkey, &self.switch_hotkey_2] {
            let hotkey = Hotkey::parse(text)?;
            if hotkey.is_escape() {
                return Err("không dùng được riêng phím Esc để chuyển ngôn ngữ".into());
            }
            if hotkey == undo && hotkey != Hotkey::default() {
                return Err(format!("phím tắt '{text}' đã dùng cho việc khác"));
            }
        }
        Ok(())
    }

    pub(crate) fn to_value(&self) -> Value {
        serde_json::to_value(self).expect("settings hold only JSON types")
    }

    /// Skips what it can't read, so that a file from another version keeps all the rest, and says
    /// whether it did.
    pub fn load(path: &Path) -> Result<(Settings, bool), String> {
        let content = match fs::read_to_string(path) {
            Ok(content) => content,
            Err(e) if e.kind() == io::ErrorKind::NotFound => {
                return Ok((Settings::default(), false));
            }
            Err(e) => return Err(format!("đọc {}: {e}", path.display())),
        };
        let invalid = |e: String| format!("{} không hợp lệ: {e}", path.display());
        let value = serde_json::from_str(&content).map_err(|e| invalid(e.to_string()))?;
        Settings::read(&value, &Settings::default()).map_err(invalid)
    }

    pub fn to_text(&self) -> String {
        format!("{:#}", self.to_value())
    }
}

fn unknown_key<'a>(given: &'a Value, known: &Value) -> Option<&'a str> {
    let (given, known) = (given.as_object()?, known.as_object()?);
    given.iter().find_map(|(key, value)| match known.get(key) {
        Some(known) => unknown_key(value, known),
        None => Some(key.as_str()),
    })
}

/// Writes a new file next to the old one and swaps them, so a crash never leaves half a file.
pub fn write_file(path: &Path, text: &str) -> Result<(), String> {
    let context = |e: io::Error| format!("lưu {}: {e}", path.display());
    if let Some(dir) = path.parent() {
        fs::create_dir_all(dir).map_err(context)?;
    }
    let draft = PathBuf::from(format!("{}.new", path.display()));
    // On the disk before the swap: a power cut must not leave the new name on an empty file.
    let write = |mut file: fs::File| {
        file.write_all(text.as_bytes())
            .and_then(|()| file.sync_all())
    };
    fs::File::create(&draft).and_then(write).map_err(context)?;
    fs::rename(&draft, path).map_err(context)
}

/// Copies a file we couldn't read all of, under the names unreadable ones are moved to, before it
/// is written over. One copy of the same content is enough: returns where a new one went.
pub fn keep_copy(path: &Path) -> Result<Option<PathBuf>, String> {
    let context = |e: io::Error| format!("cất riêng {}: {e}", path.display());
    let content = fs::read(path).map_err(context)?;
    for name in aside_names(path) {
        if !name.exists() {
            fs::write(&name, &content).map_err(context)?;
            return Ok(Some(name));
        }
        if fs::read(&name).is_ok_and(|kept| kept == content) {
            break;
        }
    }
    Ok(None)
}

fn aside_names(path: &Path) -> impl Iterator<Item = PathBuf> {
    (1..).map(|n| PathBuf::from(format!("{}.broken{n}", path.display())))
}

/// Moves an unreadable file aside under a name of its own, so that saving never overwrites it.
pub fn set_aside(path: &Path) -> Result<(), String> {
    let free = aside_names(path).find(|name| !name.exists());
    let aside = free.expect("an endless range has a free name");
    fs::rename(path, &aside).map_err(|e| format!("cất riêng {}: {e}", path.display()))
}
