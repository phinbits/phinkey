//! Spots Vietnamese typed while the language is English. Code and English text must never pass, so
//! this misses unclear words, such as `la2` and Telex `las`, on purpose.

use crate::english;
use crate::method::Method;
use crate::text::{self, Edit};
use crate::word::{Rules, Word};

const MAX_VNI_DIGITS: usize = 3;

/// The word these keys spell, when they can hardly be anything but Vietnamese.
pub fn read(keys: &str, rules: &Rules) -> Option<Word> {
    let method = rules.method?;
    if keys.chars().skip(1).any(char::is_uppercase)
        || (method == Method::Vni && !has_vni_digits(keys))
    {
        return None;
    }
    let strict = Rules {
        spell_check: true,
        foreign: false,
        ..*rules
    };
    let word = Word::typed(keys, &strict);
    let is_clear =
        method == Method::Vni || (word.has_tone() && word.has_marked_letter() && !is_english(keys));
    (word.is_finished() && is_clear).then_some(word)
}

/// Two digits or more, or one inside the word. Those in a row are a letter's mark and then a tone.
fn has_vni_digits(keys: &str) -> bool {
    let digits = keys.chars().filter(char::is_ascii_digit).count();
    let ends_in_digit = keys.ends_with(|ch: char| ch.is_ascii_digit());
    let mut pairs = keys.chars().zip(keys.chars().skip(1));
    let pairs_fit = pairs.all(|(first, second)| {
        !(first.is_ascii_digit() && second.is_ascii_digit())
            || (matches!(first, '6'..='9') && matches!(second, '1'..='5'))
    });
    let is_inside = digits == 1 && !ends_in_digit;
    (is_inside || (2..=MAX_VNI_DIGITS).contains(&digits)) && pairs_fit
}

fn is_english(keys: &str) -> bool {
    english::contains(keys) || english::looks_vietnamese(keys)
}

/// The text an automatic switch changed, kept until the user has typed on.
#[derive(Debug)]
pub struct Switched {
    shown: String,
    keys: String,
}

impl Switched {
    pub fn new(shown: String, keys: String) -> Switched {
        Switched { shown, keys }
    }

    pub fn typed(&mut self, ch: char) {
        self.shown.push(ch);
        self.keys.push(ch);
    }

    /// The edit that puts the keys back, `None` when the text is out of reach.
    pub fn undo(&self) -> Option<Edit> {
        text::change(&self.shown, &self.keys)
    }
}
