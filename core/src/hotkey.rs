//! Shortcuts written as `ctrl+shift`, `cmd+shift+z`, `ctrl+space`, `ctrl+plus`, `esc` or just `cmd`.

pub const CTRL: u32 = 1;
pub const ALT: u32 = 2;
pub const SHIFT: u32 = 4;
/// Command on macOS, the Windows key on Windows.
pub const CMD: u32 = 8;

pub const ESCAPE: char = '\u{1B}';

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Hotkey {
    mods: u32,
    key: Option<char>,
}

impl Hotkey {
    /// An empty string is "no shortcut".
    pub fn parse(text: &str) -> Result<Hotkey, String> {
        let mut hotkey = Hotkey::default();
        for part in text.split('+').map(str::trim) {
            if text.is_empty() {
                break;
            }
            match part.to_lowercase().as_str() {
                "ctrl" => hotkey.mods |= CTRL,
                "alt" => hotkey.mods |= ALT,
                "shift" => hotkey.mods |= SHIFT,
                "cmd" => hotkey.mods |= CMD,
                "space" => hotkey.key = Some(' '),
                "esc" => hotkey.key = Some(ESCAPE),
                "plus" => hotkey.key = Some('+'),
                key if is_one_visible(key) => hotkey.key = key.chars().next(),
                _ => return Err(format!("phím lạ '{part}' trong phím tắt '{text}'")),
            }
        }
        let has_command_key = hotkey.mods & !SHIFT != 0;
        if hotkey != Hotkey::default() && !has_command_key && !hotkey.is_escape() {
            return Err(format!(
                "phím tắt '{text}' cần có Ctrl, Alt, Cmd hoặc Windows"
            ));
        }
        Ok(hotkey)
    }
}

impl Hotkey {
    /// Escape alone, which every app needs for itself.
    pub fn is_escape(&self) -> bool {
        self.mods == 0 && self.key == Some(ESCAPE)
    }
}

/// Arrow and function keys arrive as private-use characters and never match a typed one.
fn is_one_visible(key: &str) -> bool {
    let mut chars = key.chars();
    let visible = |ch: char| !ch.is_control() && !('\u{E000}'..='\u{F8FF}').contains(&ch);
    chars.next().is_some_and(visible) && chars.next().is_none()
}

/// Watches keys and modifiers for one shortcut.
#[derive(Debug, Default)]
pub struct Watcher {
    hotkey: Hotkey,
    held: u32,
    /// The modifiers of a modifier-only shortcut are down and nothing else was pressed.
    armed: bool,
}

impl Watcher {
    pub fn set(&mut self, hotkey: Hotkey) {
        *self = Watcher {
            hotkey,
            ..Watcher::default()
        };
    }

    /// True when a modifier-only shortcut was pressed and let go.
    pub fn modifiers(&mut self, mods: u32) -> bool {
        let released = self.held & !mods != 0;
        let fired = self.armed && released;
        let pressed = mods & !self.held != 0;
        self.held = mods;
        self.armed = self.hotkey.key.is_none() && pressed && mods == self.hotkey.mods && mods != 0;
        fired
    }

    pub fn key(&mut self, ch: char, mods: u32) -> bool {
        self.armed = false;
        self.hotkey
            .key
            .is_some_and(|key| ch.to_lowercase().eq([key]))
            && mods == self.hotkey.mods
    }

    pub fn cancel(&mut self) {
        self.armed = false;
    }
}
