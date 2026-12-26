//! Vietnamese letters: a base letter, a mark and a tone, and the precomposed character they make.

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Mark {
    None,
    Circumflex,
    Horn,
    Breve,
    Stroke,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Tone {
    Level,
    Acute,
    Grave,
    Hook,
    Tilde,
    Dot,
}

/// Each row: base, mark, then the six tones in `Tone` order.
const VOWELS: [(char, Mark, [char; 6]); 12] = [
    ('a', Mark::None, ['a', 'á', 'à', 'ả', 'ã', 'ạ']),
    ('a', Mark::Circumflex, ['â', 'ấ', 'ầ', 'ẩ', 'ẫ', 'ậ']),
    ('a', Mark::Breve, ['ă', 'ắ', 'ằ', 'ẳ', 'ẵ', 'ặ']),
    ('e', Mark::None, ['e', 'é', 'è', 'ẻ', 'ẽ', 'ẹ']),
    ('e', Mark::Circumflex, ['ê', 'ế', 'ề', 'ể', 'ễ', 'ệ']),
    ('i', Mark::None, ['i', 'í', 'ì', 'ỉ', 'ĩ', 'ị']),
    ('o', Mark::None, ['o', 'ó', 'ò', 'ỏ', 'õ', 'ọ']),
    ('o', Mark::Circumflex, ['ô', 'ố', 'ồ', 'ổ', 'ỗ', 'ộ']),
    ('o', Mark::Horn, ['ơ', 'ớ', 'ờ', 'ở', 'ỡ', 'ợ']),
    ('u', Mark::None, ['u', 'ú', 'ù', 'ủ', 'ũ', 'ụ']),
    ('u', Mark::Horn, ['ư', 'ứ', 'ừ', 'ử', 'ữ', 'ự']),
    ('y', Mark::None, ['y', 'ý', 'ỳ', 'ỷ', 'ỹ', 'ỵ']),
];

/// Whether a shown character carries a tone.
pub fn has_tone(shown: char) -> bool {
    let lower = shown.to_lowercase().next().unwrap_or(shown);
    VOWELS
        .iter()
        .any(|(_, _, tones)| tones[1..].contains(&lower))
}

/// One typed letter. `base` is lowercase; anything that is not a Vietnamese base passes through.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Letter {
    pub base: char,
    pub upper: bool,
    pub mark: Mark,
    /// The one key that typed this whole letter, such as Telex `w` for `ư`. The same key again
    /// turns it back into the key.
    pub typed_by: Option<char>,
}

impl Letter {
    pub fn new(ch: char) -> Self {
        // Only ASCII is split into base and case: other letters may not map back one to one.
        let upper = ch.is_ascii_uppercase();
        Letter {
            base: ch.to_ascii_lowercase(),
            upper,
            mark: Mark::None,
            typed_by: None,
        }
    }

    pub fn lower(&self) -> Self {
        Letter {
            upper: false,
            ..*self
        }
    }

    pub fn is_vowel(&self) -> bool {
        matches!(self.base, 'a' | 'e' | 'i' | 'o' | 'u' | 'y')
    }

    pub fn accepts(&self, mark: Mark) -> bool {
        match mark {
            Mark::None => true,
            Mark::Circumflex => matches!(self.base, 'a' | 'e' | 'o'),
            Mark::Horn => matches!(self.base, 'o' | 'u'),
            Mark::Breve => self.base == 'a',
            Mark::Stroke => self.base == 'd',
        }
    }

    pub fn render(&self, tone: Tone) -> char {
        let lower = if self.base == 'd' && self.mark == Mark::Stroke {
            'đ'
        } else {
            VOWELS
                .iter()
                .find(|(base, mark, _)| *base == self.base && *mark == self.mark)
                .map_or(self.base, |(_, _, tones)| tones[tone as usize])
        };
        if self.upper {
            lower.to_uppercase().next().unwrap_or(lower)
        } else {
            lower
        }
    }
}
