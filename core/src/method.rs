//! Typing methods: what a key asks the word to do.

use crate::chars::{Letter, Mark, Tone};
use serde::{Deserialize, Serialize};

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Method {
    #[default]
    Vni,
    Telex,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Action {
    Tone(Tone),
    Mark(Mark),
    /// Telex doubling: the mark goes on this base letter only.
    Double(char, Mark),
    /// Telex `w`: horn or breve, or `ư` on its own.
    W,
    /// A Telex bracket: this whole letter with its horn.
    Horned(char),
}

impl Method {
    pub fn action(self, key: char) -> Option<Action> {
        match self {
            Method::Vni => vni(key),
            Method::Telex => telex(key.to_ascii_lowercase()),
        }
    }

    /// The keys that would type this letter, used to rebuild what was typed after a Backspace.
    pub fn keys_for(self, letter: &Letter) -> String {
        let plain = Letter {
            mark: Mark::None,
            ..*letter
        }
        .render(Tone::Level);
        if let Some(key) = letter.typed_by {
            return key.into();
        }
        let extra = match (self, letter.mark) {
            (_, Mark::None) => return plain.to_string(),
            (Method::Vni, Mark::Circumflex) => '6',
            (Method::Vni, Mark::Horn) => '7',
            (Method::Vni, Mark::Breve) => '8',
            (Method::Vni, Mark::Stroke) => '9',
            (Method::Telex, Mark::Circumflex | Mark::Stroke) => letter.base,
            (Method::Telex, Mark::Horn | Mark::Breve) => 'w',
        };
        format!("{plain}{extra}")
    }

    pub fn tone_key(self, tone: Tone) -> Option<char> {
        let keys = match self {
            Method::Vni => ['1', '2', '3', '4', '5'],
            Method::Telex => ['s', 'f', 'r', 'x', 'j'],
        };
        (tone != Tone::Level).then(|| keys[tone as usize - 1])
    }
}

fn vni(key: char) -> Option<Action> {
    Some(match key {
        '0' => Action::Tone(Tone::Level),
        '1' => Action::Tone(Tone::Acute),
        '2' => Action::Tone(Tone::Grave),
        '3' => Action::Tone(Tone::Hook),
        '4' => Action::Tone(Tone::Tilde),
        '5' => Action::Tone(Tone::Dot),
        '6' => Action::Mark(Mark::Circumflex),
        '7' => Action::Mark(Mark::Horn),
        '8' => Action::Mark(Mark::Breve),
        '9' => Action::Mark(Mark::Stroke),
        _ => return None,
    })
}

fn telex(key: char) -> Option<Action> {
    Some(match key {
        'z' => Action::Tone(Tone::Level),
        's' => Action::Tone(Tone::Acute),
        'f' => Action::Tone(Tone::Grave),
        'r' => Action::Tone(Tone::Hook),
        'x' => Action::Tone(Tone::Tilde),
        'j' => Action::Tone(Tone::Dot),
        'a' | 'e' | 'o' => Action::Double(key, Mark::Circumflex),
        'd' => Action::Double(key, Mark::Stroke),
        'w' => Action::W,
        '[' | '{' => Action::Horned('o'),
        ']' | '}' => Action::Horned('u'),
        _ => return None,
    })
}
