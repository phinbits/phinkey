//! Records a shortcut and writes it the way the core reads it, such as "ctrl+shift" or "cmd+z".

use rune::{Key, KeyEvent, Mods};

use crate::platform::Platform;

#[derive(Default)]
pub struct Recorder {
    field: Option<&'static str>,
    allows_escape: bool,
    held: Held,
}

/// The core's four modifiers. Rune's `cmd` is Ctrl on Windows, so `logo` stands for it here.
#[derive(Clone, Copy, Default, PartialEq, Debug)]
struct Held([bool; 4]);

const NAMES: [&str; 4] = ["ctrl", "alt", "shift", "cmd"];

impl Held {
    fn new(mods: Mods) -> Held {
        Held([mods.ctrl, mods.alt, mods.shift, mods.logo])
    }

    fn contains(self, other: Held) -> bool {
        (0..4).all(|i| self.0[i] || !other.0[i])
    }

    fn with(self, key: Option<&str>) -> String {
        let held = (0..4).filter(|&i| self.0[i]).map(|i| NAMES[i]);
        held.chain(key).collect::<Vec<_>>().join("+")
    }
}

#[derive(PartialEq, Debug)]
pub enum Step {
    Going,
    Cancelled,
    Done(String),
}

impl Recorder {
    pub fn start(&mut self, field: &'static str, allows_escape: bool) {
        *self = Recorder {
            field: Some(field),
            allows_escape,
            held: Held::default(),
        };
    }

    pub fn stop(&mut self) -> Option<&'static str> {
        self.field.take()
    }

    pub fn is_on(&self, field: &str) -> bool {
        self.field == Some(field)
    }

    pub fn is_recording(&self) -> bool {
        self.field.is_some()
    }

    /// `base` is the letter on the key, whatever the modifiers make of it.
    pub fn press(&mut self, event: &KeyEvent, base: Option<char>) -> Step {
        let held = Held::new(event.mods);
        let key = match &event.key {
            // Modifiers alone count too, once one is let go.
            Key::Modifier { .. } if held.contains(self.held) => {
                self.held = held;
                return Step::Going;
            }
            Key::Modifier { .. } => return Step::Done(self.held.with(None)),
            Key::Escape if held == Held::default() && !self.allows_escape => {
                return Step::Cancelled;
            }
            Key::Escape => "esc".to_owned(),
            Key::Text(text) => match base {
                Some(base) => base.to_string(),
                None => text.clone(),
            },
            Key::Command(ch) => base.unwrap_or(*ch).to_string(),
            _ => return Step::Going,
        };
        let key = match key.as_str() {
            " " => "space".to_owned(),
            "+" => "plus".to_owned(),
            _ => key.to_lowercase(),
        };
        Step::Done(held.with(Some(&key)))
    }
}

/// How a shortcut is shown to the user.
pub fn label(shortcut: &str, platform: Platform) -> String {
    let parts: Vec<&str> = shortcut
        .split('+')
        .filter(|part| !part.is_empty())
        .collect();
    let name = |part: &str| {
        let known = match (part, platform) {
            ("ctrl", Platform::Mac) => "⌃",
            ("alt", Platform::Mac) => "⌥",
            ("shift", Platform::Mac) => "⇧",
            ("cmd", Platform::Mac) => "⌘",
            ("ctrl", _) => "Ctrl",
            ("alt", _) => "Alt",
            ("shift", _) => "Shift",
            ("cmd", _) => "Win",
            ("space", _) => "Dấu cách",
            ("esc", _) => "Esc",
            ("plus", _) => "+",
            _ => return part.to_uppercase(),
        };
        known.to_owned()
    };
    // One modifier alone is hard to read as a symbol only.
    let spelled = match (shortcut, platform) {
        ("ctrl", Platform::Mac) => "⌃ Ctrl",
        ("alt", Platform::Mac) => "⌥ Option",
        ("shift", Platform::Mac) => "⇧ Shift",
        ("cmd", Platform::Mac) => "⌘ Command",
        _ => "",
    };
    if !spelled.is_empty() {
        return spelled.to_owned();
    }
    let gap = if platform == Platform::Mac {
        " "
    } else {
        " + "
    };
    parts.into_iter().map(name).collect::<Vec<_>>().join(gap)
}

#[cfg(test)]
mod tests {
    use super::*;
    use rune::Modifier;

    fn mods(names: &[&str]) -> Mods {
        let has = |name| names.contains(&name);
        // As Rune reports them on macOS.
        Mods {
            ctrl: has("ctrl"),
            alt: has("alt"),
            shift: has("shift"),
            cmd: has("cmd"),
            logo: has("cmd"),
        }
    }

    fn modifier(held: &[&str], pressed: bool) -> KeyEvent {
        KeyEvent {
            key: Key::Modifier {
                modifier: Modifier::ShiftLeft,
                pressed,
            },
            mods: mods(held),
        }
    }

    fn recorder(allows_escape: bool) -> Recorder {
        let mut recorder = Recorder::default();
        recorder.start("field", allows_escape);
        recorder
    }

    #[test]
    fn modifiers_alone_count_once_let_go() {
        let mut recorder = recorder(false);
        assert_eq!(
            recorder.press(&modifier(&["ctrl"], true), None),
            Step::Going
        );
        assert_eq!(
            recorder.press(&modifier(&["ctrl", "shift"], true), None),
            Step::Going
        );
        assert_eq!(
            recorder.press(&modifier(&["shift"], false), None),
            Step::Done("ctrl+shift".into())
        );
    }

    #[test]
    fn a_key_is_named_by_its_letter() {
        let press = |key, held: &[&str], base| {
            recorder(false).press(
                &KeyEvent {
                    key,
                    mods: mods(held),
                },
                base,
            )
        };
        assert_eq!(
            press(Key::Command('z'), &["cmd", "shift"], Some('z')),
            Step::Done("shift+cmd+z".into())
        );
        assert_eq!(
            press(Key::Text("Ω".into()), &["alt"], Some('z')),
            Step::Done("alt+z".into())
        );
        assert_eq!(
            press(Key::Text(" ".into()), &["ctrl"], Some(' ')),
            Step::Done("ctrl+space".into())
        );
        assert_eq!(press(Key::Left, &["ctrl"], None), Step::Going);
    }

    #[test]
    fn escape_cancels_unless_the_field_takes_it() {
        let escape = KeyEvent {
            key: Key::Escape,
            mods: Mods::default(),
        };
        assert_eq!(recorder(false).press(&escape, None), Step::Cancelled);
        assert_eq!(
            recorder(true).press(&escape, None),
            Step::Done("esc".into())
        );
    }

    #[test]
    fn labels_follow_the_system() {
        assert_eq!(label("ctrl+shift", Platform::Mac), "⌃ ⇧");
        assert_eq!(label("ctrl+shift", Platform::Windows), "Ctrl + Shift");
        assert_eq!(label("ctrl", Platform::Mac), "⌃ Ctrl");
        assert_eq!(label("cmd+plus", Platform::Windows), "Win + +");
    }
}
