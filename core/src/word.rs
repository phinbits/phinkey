//! The word being typed: keys go in, the text it should show comes out.

use crate::chars::{Letter, Mark, Tone};
use crate::english;
use crate::method::{Action, Method};
use crate::syllable::{self, Shape};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Rules {
    /// `None` while typing English: letters are only recorded, for macros.
    pub method: Option<Method>,
    pub modern_tone: bool,
    pub free_marking: bool,
    /// Marks go only on what can be a Vietnamese syllable.
    pub spell_check: bool,
    /// Words may also start with consonants of borrowed words.
    pub foreign: bool,
    /// Telex `w` types `ư` where there is nothing to put a mark on.
    pub telex_w: bool,
    /// Telex `[` and `]` type `ơ` and `ư`.
    pub telex_brackets: bool,
    /// The first letter of a sentence is made a capital.
    pub capitals: bool,
}

#[derive(Clone, Debug)]
pub struct Word {
    letters: Vec<Letter>,
    tone: Tone,
    keys: String,
    /// Set after an undo such as `a11`: the rest of the word is typed as is.
    literal: bool,
}

impl Default for Word {
    fn default() -> Self {
        Word {
            letters: Vec::new(),
            tone: Tone::Level,
            keys: String::new(),
            literal: false,
        }
    }
}

impl Word {
    pub fn is_empty(&self) -> bool {
        self.letters.is_empty()
    }

    pub fn len(&self) -> usize {
        self.letters.len()
    }

    /// The keys as typed, before any mark was applied.
    pub fn keys(&self) -> &str {
        &self.keys
    }

    /// The word these keys type.
    pub fn typed(keys: &str, rules: &Rules) -> Self {
        let mut word = Word::default();
        keys.chars().for_each(|key| word.push(key, rules));
        word
    }

    /// A word that stays exactly as it was typed.
    pub fn as_typed(keys: &str) -> Self {
        Word {
            letters: keys.chars().map(Letter::new).collect(),
            keys: keys.to_owned(),
            literal: true,
            ..Word::default()
        }
    }

    /// Whether a mark was taken off again, so that the word shows a key as a letter.
    pub fn is_literal(&self) -> bool {
        self.literal
    }

    pub fn has_tone(&self) -> bool {
        self.tone != Tone::Level
    }

    pub fn has_marked_letter(&self) -> bool {
        self.letters.iter().any(|l| l.mark != Mark::None)
    }

    fn is_marked(&self) -> bool {
        self.has_tone() || self.has_marked_letter()
    }

    /// Whether this is a whole Vietnamese syllable with marks, without borrowed consonants.
    pub fn is_finished(&self) -> bool {
        !self.literal && self.is_marked() && syllable::is_finished(&self.letters, self.tone, false)
    }

    /// Whether marks were added to something that is no Vietnamese word. An undo such as `a11` was
    /// a choice, and `đ` alone makes abbreviations such as `đt` and `VNĐ`.
    pub fn is_misspelt(&self, rules: &Rules) -> bool {
        let only_stroked = self.tone == Tone::Level
            && self
                .letters
                .iter()
                .all(|l| matches!(l.mark, Mark::None | Mark::Stroke));
        let is_abbreviation =
            !self.letters.iter().any(Letter::is_vowel) || self.letters.iter().all(|l| l.upper);
        !self.literal
            && self.is_marked()
            && !(only_stroked && is_abbreviation)
            && !syllable::is_finished(&self.letters, self.tone, rules.foreign)
    }

    /// Whether the keys spell a common English word that Telex changes.
    pub fn is_english(&self, rules: &Rules) -> bool {
        rules.method == Some(Method::Telex) && english::contains(&self.keys)
    }

    /// Whether this key, which is no letter or digit, types a letter here.
    pub fn takes(&self, key: char, rules: &Rules) -> bool {
        let action = rules.method.and_then(|m| m.action(key));
        let Some(Action::Horned(base)) = action.filter(|_| rules.telex_brackets) else {
            return false;
        };
        let repeats = self.ends_in_bracket(key);
        repeats || (!self.literal && self.can_end_in(base, rules))
    }

    /// Whether a horned letter can follow: it starts the vowels, or is the `ơ` of `ươ`.
    fn can_end_in(&self, base: char, rules: &Rules) -> bool {
        let mut longer = self.letters.clone();
        longer.push(Letter::new(base));
        let last = longer.len() - 1;
        let is_pair = base == 'o' && last > 0 && longer[last - 1].base == 'u';
        syllable::parse(&longer, rules.foreign).is_some_and(|s| s.vowels == last || is_pair)
    }

    pub fn push(&mut self, key: char, rules: &Rules) {
        self.keys.push(key);
        let action = rules
            .method
            .filter(|_| !self.literal)
            .and_then(|m| m.action(key));
        if !action.is_some_and(|a| self.apply(a, key, rules)) {
            self.letters.push(Letter::new(key));
        }
        self.pair_horns(rules);
        self.drop_horn_before_circumflex(rules);
    }

    /// Removes the last letter. `keeps_tone` is false when that letter was showing the tone.
    pub fn pop(&mut self, method: Option<Method>, keeps_tone: bool) {
        self.letters.pop();
        self.literal = false;
        if !keeps_tone {
            self.tone = Tone::Level;
        }
        self.keys = match method {
            None => self.letters.iter().map(|l| l.render(Tone::Level)).collect(),
            Some(m) => {
                let marks = self
                    .letters
                    .iter()
                    .map(|l| m.keys_for(l))
                    .collect::<String>();
                marks + &m.tone_key(self.tone).map(String::from).unwrap_or_default()
            }
        };
    }

    pub fn render(&self, rules: &Rules) -> String {
        let toned = self.tone_index(rules);
        let tone_at = |i| {
            if toned == Some(i) {
                self.tone
            } else {
                Tone::Level
            }
        };
        self.letters
            .iter()
            .enumerate()
            .map(|(i, l)| l.render(tone_at(i)))
            .collect()
    }

    fn tone_index(&self, rules: &Rules) -> Option<usize> {
        if self.tone == Tone::Level {
            return None;
        }
        match syllable::parse(&self.letters, rules.foreign) {
            Some(shape) if shape.has_vowel() => Some(syllable::tone_position(
                &self.letters,
                shape,
                rules.modern_tone,
            )),
            _ => self.tone_index_of_longest_syllable(rules).or_else(|| {
                let shape = syllable::loose(&self.letters)?;
                Some(syllable::tone_position(
                    &self.letters,
                    shape,
                    rules.modern_tone,
                ))
            }),
        }
    }

    /// The word stopped being Vietnamese after the tone was typed: keep the tone where it was.
    fn tone_index_of_longest_syllable(&self, rules: &Rules) -> Option<usize> {
        (1..self.letters.len()).rev().find_map(|n| {
            let part = &self.letters[..n];
            let shape = syllable::parse(part, rules.foreign).filter(Shape::has_vowel)?;
            Some(syllable::tone_position(part, shape, rules.modern_tone))
        })
    }

    /// Applies a key's action. False means the key is an ordinary letter here.
    fn apply(&mut self, action: Action, key: char, rules: &Rules) -> bool {
        match action {
            Action::Mark(Mark::Stroke) | Action::Double(_, Mark::Stroke) => self.stroke(key, rules),
            Action::Tone(tone) => self
                .syllable(rules)
                .is_some_and(|s| self.set_tone(tone, key, s, rules)),
            Action::Mark(Mark::Horn) => self.syllable(rules).is_some_and(|s| self.horn(key, s)),
            Action::Mark(mark) => self
                .syllable(rules)
                .is_some_and(|s| self.mark_last(mark, key, s, None)),
            Action::Double(base, mark) => self
                .syllable(rules)
                .is_some_and(|s| self.mark_last(mark, key, s, Some(base))),
            Action::W => self.telex_w(key, rules),
            Action::Horned(base) => self.horned(base, key),
        }
    }

    /// The syllable a mark may be added to, honouring the free-marking setting.
    fn syllable(&self, rules: &Rules) -> Option<Shape> {
        let shape = syllable::parse(&self.letters, rules.foreign)
            .filter(Shape::has_vowel)
            .or_else(|| {
                (!rules.spell_check)
                    .then(|| syllable::loose(&self.letters))
                    .flatten()
            })?;
        (rules.free_marking || shape.finals == self.letters.len()).then_some(shape)
    }

    /// The same key again takes the mark off and types the key itself.
    fn undo(&mut self, key: char) -> bool {
        self.letters.push(Letter::new(key));
        self.literal = true;
        true
    }

    fn set_tone(&mut self, tone: Tone, key: char, shape: Shape, rules: &Rules) -> bool {
        if tone == Tone::Level {
            let had_tone = self.tone != Tone::Level;
            self.tone = Tone::Level;
            return had_tone;
        }
        if self.tone == tone {
            self.tone = Tone::Level;
            return self.undo(key);
        }
        if rules.spell_check
            && syllable::ends_in_stop(&self.letters, shape)
            && !matches!(tone, Tone::Acute | Tone::Dot)
        {
            return false;
        }
        self.tone = tone;
        true
    }

    /// Whether a `d` at the end may take the stroke: the word has no vowel, as in `VNĐ`, or is in
    /// capitals with a consonant before the `d`, as in `UBKTĐ`.
    fn is_abbreviation(&self) -> bool {
        let before = self.letters.iter().rev().nth(1);
        !self.letters.iter().any(Letter::is_vowel)
            || (self.letters.iter().all(|l| l.upper) && before.is_some_and(|l| !l.is_vowel()))
    }

    /// `đ`: the `d` that starts the word, or the one that ends an abbreviation.
    fn stroke(&mut self, key: char, rules: &Rules) -> bool {
        let target = match self.letters.last() {
            Some(last) if last.base == 'd' && self.is_abbreviation() => self.letters.len() - 1,
            Some(_)
                if rules.free_marking
                    && self.letters[0].base == 'd'
                    && (!rules.spell_check
                        || syllable::parse(&self.letters, rules.foreign).is_some()) =>
            {
                0
            }
            _ => return false,
        };
        self.toggle(&[target], Mark::Stroke, key)
    }

    fn mark_last(&mut self, mark: Mark, key: char, shape: Shape, base: Option<char>) -> bool {
        let nucleus = shape.vowels..shape.finals;
        let fits = |i: usize| {
            let letter = &self.letters[i];
            letter.accepts(mark)
                && base.is_none_or(|b| b == letter.base)
                && (mark != Mark::Circumflex
                    || syllable::circumflex_fits(&self.letters[nucleus.clone()], i - shape.vowels))
        };
        let Some(target) = nucleus.clone().rev().find(|&i| fits(i)) else {
            return false;
        };
        // `ươ` and `ưo` become `uô`: the horn on the `u` only belongs to the pair.
        if mark == Mark::Circumflex
            && self.letters[target].base == 'o'
            && target > shape.vowels
            && self.letters[target - 1].mark == Mark::Horn
        {
            self.letters[target - 1].mark = Mark::None;
            self.letters[target - 1].typed_by = None;
        }
        self.toggle(&[target], mark, key)
    }

    fn horn(&mut self, key: char, shape: Shape) -> bool {
        let nucleus = shape.vowels..shape.finals;
        if let Some(u) = self.uo_pair(shape) {
            let ends_word = u + 2 == self.letters.len();
            let initial: String = self.letters[..shape.vowels]
                .iter()
                .map(|l| l.base)
                .collect();
            // `thuở`, `huơ` and `khuơ` have a plain `u`; any letter after them makes it `ươ`.
            if ends_word
                && self.letters[u].mark == Mark::None
                && matches!(initial.as_str(), "h" | "th" | "kh")
            {
                return self.toggle(&[u + 1], Mark::Horn, key);
            }
            return self.toggle(&[u, u + 1], Mark::Horn, key);
        }
        let target = nucleus
            .into_iter()
            .find(|&i| self.letters[i].accepts(Mark::Horn));
        let Some(u) = target else {
            return false;
        };
        // `ưâ` is never right: `uâ` becomes `ưa` at the end of a word, and stays `uâ` inside it.
        if self.letters[u].mark == Mark::None && self.has_circumflexed_a(u + 1) {
            if u + 2 < self.letters.len() {
                return false;
            }
            self.letters[u + 1].mark = Mark::None;
        }
        self.toggle(&[u], Mark::Horn, key)
    }

    fn has_circumflexed_a(&self, at: usize) -> bool {
        self.letters
            .get(at)
            .is_some_and(|l| l.base == 'a' && l.mark == Mark::Circumflex)
    }

    /// `ưâ` followed by another letter is always `uâ`, as in `chuân`. At the end of a word the
    /// horn stays, so that the same key again gives `chưaa`.
    fn drop_horn_before_circumflex(&mut self, rules: &Rules) {
        if self.literal {
            return;
        }
        let Some(shape) = syllable::parse(&self.letters, rules.foreign) else {
            return;
        };
        let horned = (shape.vowels..shape.finals)
            .find(|&i| self.letters[i].mark == Mark::Horn && self.has_circumflexed_a(i + 1));
        if let Some(u) = horned.filter(|u| u + 2 < self.letters.len()) {
            self.letters[u].mark = Mark::None;
            self.letters[u].typed_by = None;
        }
    }

    fn telex_w(&mut self, key: char, rules: &Rules) -> bool {
        let typed = self.letters.last().and_then(|l| l.typed_by);
        if let Some(typed) = typed.filter(|typed| typed.eq_ignore_ascii_case(&key)) {
            self.letters.pop();
            return self.undo(typed);
        }
        if let Some(shape) = self.syllable(rules) {
            let nucleus = &self.letters[shape.vowels..shape.finals];
            let has = |base| nucleus.iter().any(|l| l.base == base);
            // `ưa` only ends a word: with a last consonant it is `uă`.
            let horned_u = nucleus[0].base == 'u' && shape.finals == self.letters.len();
            return if has('a') && !horned_u {
                self.mark_last(Mark::Breve, key, shape, None)
            } else {
                self.horn(key, shape)
            };
        }
        let starts_syllable =
            syllable::parse(&self.letters, rules.foreign).is_some_and(|s| !s.has_vowel());
        starts_syllable && rules.telex_w && self.push_horned('u', key)
    }

    fn horned(&mut self, base: char, key: char) -> bool {
        if self.ends_in_bracket(key) {
            self.letters.pop();
            return self.undo(key);
        }
        self.push_horned(base, key)
    }

    /// Whether this bracket typed the last letter, with or without Shift: the first letter of a
    /// sentence gets the Shift from us.
    fn ends_in_bracket(&self, key: char) -> bool {
        let typed = self.letters.last().and_then(|l| l.typed_by);
        typed.is_some_and(|typed| Method::Telex.action(typed) == Method::Telex.action(key))
    }

    fn push_horned(&mut self, base: char, key: char) -> bool {
        self.letters.push(Letter {
            base,
            upper: key.is_ascii_uppercase() || matches!(key, '{' | '}'),
            mark: Mark::Horn,
            typed_by: Some(key),
        });
        true
    }

    /// Sets the mark, or undoes it when every target already has it.
    fn toggle(&mut self, targets: &[usize], mark: Mark, key: char) -> bool {
        let undo = targets.iter().all(|&i| self.letters[i].mark == mark);
        for &i in targets {
            self.letters[i].mark = if undo { Mark::None } else { mark };
            self.letters[i].typed_by = None;
        }
        !undo || self.undo(key)
    }

    fn uo_pair(&self, shape: Shape) -> Option<usize> {
        (shape.vowels..shape.finals.saturating_sub(1))
            .find(|&i| self.letters[i].base == 'u' && self.letters[i + 1].base == 'o')
    }

    /// `ưo` or `uơ` followed by another letter is always `ươ`, as in `thương`.
    fn pair_horns(&mut self, rules: &Rules) {
        if self.literal {
            return;
        }
        let Some(shape) = syllable::parse(&self.letters, rules.foreign) else {
            return;
        };
        let Some(u) = self.uo_pair(shape).filter(|u| u + 2 < self.letters.len()) else {
            return;
        };
        let (first, second) = (self.letters[u].mark, self.letters[u + 1].mark);
        if (first == Mark::Horn && second == Mark::None)
            || (first == Mark::None && second == Mark::Horn)
        {
            self.letters[u].mark = Mark::Horn;
            self.letters[u + 1].mark = Mark::Horn;
        }
    }
}
