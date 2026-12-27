//! What was typed since the caret last jumped, and the edit each key needs.

use crate::auto_switch::{self, Switched};
use crate::chars;
use crate::macros::{self, Table};
use crate::word::{Rules, Word};

/// What may happen to a finished word.
#[derive(Clone, Copy, Debug, Default)]
pub struct Ending<'a> {
    pub macros: Option<&'a Table>,
    /// Put back the typed keys of a word that isn't Vietnamese.
    pub restores_misspelt: bool,
    /// Put back an English word that Telex turned into something else.
    pub restores_english: bool,
}

const MAX_PIECES: usize = 64;
/// Later letters of a longer word are only counted, so that a key held down costs nothing.
const MAX_WORD: usize = 48;

/// Replace the last `backspaces` characters with `text`.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Edit {
    pub backspaces: usize,
    pub text: String,
}

#[derive(Clone, Debug)]
enum Piece {
    /// With what the app shows of it, and how many letters came after those kept.
    Word(Word, String, usize),
    /// Any character that isn't a letter or digit, as a string so that a token can borrow it.
    Break(String),
}

impl Piece {
    fn shown(&self) -> &str {
        match self {
            Piece::Word(_, shown, _) => shown,
            Piece::Break(text) => text,
        }
    }

    fn is_space(&self) -> bool {
        matches!(self, Piece::Break(text) if text.trim().is_empty())
    }

    fn is_one_of(&self, marks: &str) -> bool {
        matches!(self, Piece::Break(text) if marks.contains(text.as_str()))
    }
}

/// Where the caret is in a sentence, to know when a capital is due.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
enum Sentence {
    #[default]
    Within,
    /// After its last mark, but before any space.
    Ended,
    Starting,
}

impl Sentence {
    fn after(self, ch: char, before: Option<char>) -> Sentence {
        match ch {
            '\r' => Sentence::Starting,
            // Dots in a row trail off and end nothing.
            '.' if before == Some('.') => Sentence::Within,
            '.' | '!' | '?' => Sentence::Ended,
            _ if ch.is_whitespace() && self == Sentence::Ended => Sentence::Starting,
            _ if ch.is_whitespace() => self,
            '"' | '\'' | '”' | '’' | ')' | ']' | '(' | '“' | '-' | '•' => self,
            _ => Sentence::Within,
        }
    }
}

#[derive(Debug, Default)]
pub struct Typing {
    past: Vec<Piece>,
    word: Word,
    /// The current word as the app shows it.
    shown: String,
    /// Letters after the first `MAX_WORD` of the current word.
    beyond: usize,
    sentence: Sentence,
    /// The current word got its capital from us, so a macro is looked up without it too.
    capitalised: bool,
}

impl Typing {
    pub fn reset(&mut self) {
        *self = Typing::default();
    }

    /// Handles a typed character. `None` means the key does what it normally does.
    pub fn insert(&mut self, ch: char, rules: &Rules, ending: Ending) -> Option<Edit> {
        if ch.is_alphanumeric() || self.word.takes(ch, rules) {
            return self.insert_letter(ch, rules);
        }
        let sentence = self.sentence.after(ch, self.last_break());
        let expanded = ending
            .macros
            .filter(|_| self.beyond == 0)
            .and_then(|table| self.expand(ch, table));
        let edit = match expanded {
            Some(_) => {
                self.reset();
                expanded
            }
            None => {
                let restored = self.restore(ch, rules, ending);
                self.end_word();
                restored
            }
        };
        self.sentence = sentence;
        // After a macro too: the trigger may itself start the next one, as `:` in `rcm:->`.
        self.past.push(Piece::Break(ch.into()));
        if self.past.len() > MAX_PIECES {
            self.past.drain(..MAX_PIECES / 2);
        }
        edit
    }

    /// The character just before the caret, when it is no part of a word.
    fn last_break(&self) -> Option<char> {
        match self.past.last() {
            Some(Piece::Break(text)) if self.word.is_empty() => text.chars().next(),
            _ => None,
        }
    }

    fn restore(&mut self, trigger: char, rules: &Rules, ending: Ending) -> Option<Edit> {
        let restores = self.is_changed()
            && ((ending.restores_misspelt && self.word.is_misspelt(rules))
                || (ending.restores_english && self.word.is_english(rules)));
        let mut edit = restores.then(|| self.show_keys())?;
        if !trigger.is_control() {
            edit.text.push(trigger);
        }
        Some(edit)
    }

    /// Types the current word again under other rules, after the language changed. Earlier words
    /// are forgotten.
    pub fn retype(&mut self, rules: &Rules) -> Option<Edit> {
        if self.beyond > 0 {
            self.past.clear();
            return None;
        }
        // Who typed `gooogle` for `google` wants `google`.
        let keys = match self.word.is_literal() {
            true => &self.shown,
            false => self.word.keys(),
        };
        let word = Word::typed(keys, rules);
        let shown = word.render(rules);
        let edit = change(&self.shown, &shown);
        *self = Typing {
            word,
            shown,
            capitalised: self.capitalised,
            ..Typing::default()
        };
        edit
    }

    /// Rewrites the word that the space just typed has ended, when it is clearly Vietnamese. It may
    /// stand in quotes or before a comma, but not inside a path or a name such as `x-vie6t5`.
    pub fn read_vietnamese(&mut self, rules: &Rules) -> Option<(Edit, Switched)> {
        let (Piece::Break(space), before) = self.past.split_last()? else {
            return None;
        };
        let space = space.chars().next().filter(|ch| ch.is_whitespace())?;
        let start = before
            .iter()
            .rposition(Piece::is_space)
            .map_or(0, |at| at + 1);
        let is_word = |piece: &Piece| matches!(piece, Piece::Word(..));
        let at = start + before[start..].iter().position(is_word)?;
        let is_alone = !before[at + 1..].iter().any(is_word)
            && before[start..at].iter().all(|p| p.is_one_of("\"'“‘([{*"))
            && before[at + 1..]
                .iter()
                .all(|p| p.is_one_of("\"'”’)]}*.,;:!?…"));
        let Piece::Word(typed, keys, _) = &before[at] else {
            return None;
        };
        // What was deleted and typed again may differ from what the app shows.
        let word = auto_switch::read(keys, rules).filter(|_| is_alone && typed.keys() == keys)?;
        let shown = word.render(rules);
        let closing: String = before[at + 1..].iter().map(Piece::shown).collect();
        let (mut old, mut new) = (format!("{keys}{closing}"), format!("{shown}{closing}"));
        let mut edit = difference(&old, &new);
        if space.is_control() {
            // Enter may have sent the text and Tab may have left the field.
            (old, new) = Default::default();
        } else {
            for text in [&mut edit.text, &mut old, &mut new] {
                text.push(space);
            }
        }
        self.past[at] = Piece::Word(word, shown, 0);
        Some((edit, Switched::new(new, old)))
    }

    /// Turns the word being typed back into its keys. `None` when it already shows them.
    pub fn undo_marks(&mut self) -> Option<Edit> {
        self.is_changed().then(|| self.show_keys())
    }

    fn is_changed(&self) -> bool {
        self.beyond == 0 && self.shown != self.word.keys()
    }

    fn show_keys(&mut self) -> Edit {
        self.word = Word::as_typed(self.word.keys());
        let shown = std::mem::replace(&mut self.shown, self.word.keys().to_owned());
        difference(&shown, &self.shown)
    }

    fn insert_letter(&mut self, ch: char, rules: &Rules) -> Option<Edit> {
        if self.word.len() >= MAX_WORD {
            self.beyond += 1;
            return None;
        }
        let typed = ch;
        let ch = if self.word.is_empty() && self.is_capital_due(rules) {
            capital(ch)
        } else {
            ch
        };
        self.capitalised |= ch != typed;
        self.sentence = Sentence::Within;
        self.word.push(ch, rules);
        let next = self.word.render(rules);
        let edit = difference(&self.shown, &next);
        self.shown = next;
        let plain = edit.backspaces == 0 && edit.text.chars().eq([typed]);
        (!plain).then_some(edit)
    }

    fn is_capital_due(&self, rules: &Rules) -> bool {
        rules.capitals && self.sentence == Sentence::Starting
    }

    /// The app deletes one character by itself; this only follows along.
    pub fn backspace(&mut self, rules: &Rules) {
        // Whoever deletes our capital wants a small letter.
        self.sentence = Sentence::Within;
        if self.beyond > 0 {
            self.beyond -= 1;
            return;
        }
        if !self.word.is_empty() {
            self.shown.pop();
            let keeps_tone = self.shown.chars().any(chars::has_tone);
            self.word.pop(rules.method, keeps_tone);
            self.capitalised &= !self.word.is_empty();
            return;
        }
        // After Enter or Tab the caret may be in another field, where the word before isn't.
        if matches!(self.past.pop(), Some(Piece::Break(text)) if text == "\r" || text == "\t") {
            self.past.clear();
            return;
        }
        if matches!(self.past.last(), Some(Piece::Word(..))) {
            let Some(Piece::Word(word, shown, beyond)) = self.past.pop() else {
                return;
            };
            (self.word, self.shown, self.beyond) = (word, shown, beyond);
        }
    }

    fn end_word(&mut self) {
        self.capitalised = false;
        if !self.word.is_empty() {
            self.past.push(Piece::Word(
                std::mem::take(&mut self.word),
                std::mem::take(&mut self.shown),
                std::mem::take(&mut self.beyond),
            ));
        }
    }

    fn expand(&self, trigger: char, table: &Table) -> Option<Edit> {
        let token = self.token();
        self.expand_token(&token, trigger, table).or_else(|| {
            let small = self.shown.to_lowercase();
            let small_keys = self.word.keys().to_lowercase();
            let (_, before) = token.split_last().filter(|_| self.capitalised)?;
            let token = [before, &[(small.as_str(), small_keys.as_str())]].concat();
            let edit = self.expand_token(&token, trigger, table)?;
            let mut text = edit.text.chars();
            let first = text.next().map(capital);
            Some(Edit {
                text: first.into_iter().chain(text).collect(),
                ..edit
            })
        })
    }

    fn expand_token(&self, token: &[(&str, &str)], trigger: char, table: &Table) -> Option<Edit> {
        let shown: String = token.iter().map(|(shown, _)| *shown).collect();
        let typed: String = token.iter().map(|(_, keys)| *keys).collect();
        let continues = |text| macros::continues(table, text, trigger);
        if !trigger.is_whitespace() && (continues(&shown) || continues(&typed)) {
            return None;
        }
        let (length, value) = macros::find(table, &shown).or_else(|| {
            // A macro whose name also types an accent, such as `a1`, is matched by its keys.
            let (length, value) = macros::find(table, &typed)?;
            Some((shown_length(token, length)?, value))
        })?;
        let mut text = value.to_owned();
        if !trigger.is_control() {
            text.push(trigger);
        }
        Some(Edit {
            backspaces: length,
            text,
        })
    }

    /// What was typed since the last space, in parts: as shown and as keys.
    fn token(&self) -> Vec<(&str, &str)> {
        let start = self
            .past
            .iter()
            .rposition(Piece::is_space)
            .map_or(0, |at| at + 1);
        let past = self.past[start..].iter().map(|piece| match piece {
            Piece::Word(word, shown, _) => (shown.as_str(), word.keys()),
            Piece::Break(text) => (text.as_str(), text.as_str()),
        });
        past.chain([(self.shown.as_str(), self.word.keys())])
            .collect()
    }
}

fn capital(ch: char) -> char {
    match ch {
        // The Telex brackets type letters as well.
        '[' => '{',
        ']' => '}',
        _ => {
            let mut upper = ch.to_uppercase();
            // Some letters, such as `ß`, have no single capital.
            match (upper.next(), upper.next()) {
                (Some(one), None) => one,
                _ => ch,
            }
        }
    }
}

/// How many shown characters the last `keys` typed keys make. A macro always starts a part.
fn shown_length(token: &[(&str, &str)], keys: usize) -> Option<usize> {
    let (mut typed, mut shown) = (0, 0);
    for (part, part_keys) in token.iter().rev() {
        typed += part_keys.chars().count();
        shown += part.chars().count();
        if typed >= keys {
            break;
        }
    }
    (typed == keys).then_some(shown)
}

/// `None` when both are the same.
pub fn change(shown: &str, next: &str) -> Option<Edit> {
    Some(difference(shown, next)).filter(|edit| *edit != Edit::default())
}

fn difference(shown: &str, next: &str) -> Edit {
    let common = shown
        .chars()
        .zip(next.chars())
        .take_while(|(a, b)| a == b)
        .count();
    Edit {
        backspaces: shown.chars().count() - common,
        text: next.chars().skip(common).collect(),
    }
}
