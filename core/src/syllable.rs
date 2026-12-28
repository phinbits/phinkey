//! The shape of a Vietnamese syllable: first consonant, vowels, last consonant, and where the tone goes.

use crate::chars::{Letter, Mark, Tone};

const INITIALS: [&str; 28] = [
    "", "b", "c", "ch", "d", "g", "gh", "gi", "h", "k", "kh", "l", "m", "n", "ng", "ngh", "nh",
    "p", "ph", "q", "qu", "r", "s", "t", "th", "tr", "v", "x",
];

/// First consonants of borrowed words and place names, such as `dzô` and `Krông`. `dr` is `đr`.
const FOREIGN_INITIALS: [&str; 22] = [
    "bl", "br", "cl", "cr", "dr", "dz", "f", "fl", "fr", "gl", "gr", "hr", "j", "kl", "kr", "pl",
    "pr", "sl", "st", "w", "xr", "z",
];

/// Vowel groups that may be followed by a last consonant.
const OPEN_NUCLEI: [&str; 16] = [
    "a", "e", "i", "o", "u", "y", "oa", "oe", "oo", "ua", "ue", "uo", "uy", "uye", "ie", "ye",
];

/// Vowel groups that end the syllable.
const CLOSED_NUCLEI: [&str; 24] = [
    "ai", "ao", "au", "ay", "eo", "eu", "ia", "ieu", "iu", "oai", "oao", "oay", "oeo", "oi", "uao",
    "uay", "ueu", "ui", "uoi", "uou", "uu", "uya", "uyu", "yeu",
];

const FINALS: [&str; 10] = ["", "c", "ch", "k", "m", "n", "ng", "nh", "p", "t"];

/// Index ranges into the word: `..vowels` is the first consonant, `finals..` the last one.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Shape {
    pub vowels: usize,
    pub finals: usize,
}

impl Shape {
    pub fn has_vowel(&self) -> bool {
        self.finals > self.vowels
    }
}

/// Splits the word, or returns `None` when it can't be the start of a Vietnamese syllable.
/// `foreign` also allows the first consonants of borrowed words.
pub fn parse(letters: &[Letter], foreign: bool) -> Option<Shape> {
    let bases: String = letters.iter().map(|l| l.base).collect();
    if bases.len() != letters.len() {
        return None; // a non-ASCII letter
    }
    let vowels = initial_len(&bases, letters);
    let finals = letters[vowels..]
        .iter()
        .position(|l| !l.is_vowel())
        .map_or(letters.len(), |n| vowels + n);
    let (initial, nucleus, last) = (&bases[..vowels], &bases[vowels..finals], &bases[finals..]);
    let open = OPEN_NUCLEI.contains(&nucleus);
    let valid = (INITIALS.contains(&initial) || (foreign && FOREIGN_INITIALS.contains(&initial)))
        && FINALS.contains(&last)
        && if last.is_empty() {
            nucleus.is_empty() || open || CLOSED_NUCLEI.contains(&nucleus)
        } else {
            open
        };
    valid.then_some(Shape { vowels, finals })
}

/// Where marks may go in a word that is no Vietnamese syllable: its last group of vowels.
pub fn loose(letters: &[Letter]) -> Option<Shape> {
    let finals = letters.iter().rposition(Letter::is_vowel)? + 1;
    let before = letters[..finals].iter().rposition(|l| !l.is_vowel());
    Some(Shape {
        vowels: before.map_or(0, |at| at + 1),
        finals,
    })
}

/// Vowels with their marks, and the last consonants each may have. `-` is none.
const RHYMES: [(&str, &str); 58] = [
    ("a", "- c ch k m n ng nh p t"),
    // Alone they are the names of the letters.
    ("ă", "- c k m n ng p t"),
    ("â", "- c k m n ng p t"),
    ("e", "- c k m n ng p t"),
    ("ê", "- c ch k m n ng nh p t"),
    ("i", "- c ch k m n ng nh p t"),
    ("o", "- c k m n ng p t"),
    ("ô", "- c k m n ng p t"),
    ("ơ", "- m n p t"),
    ("u", "- c k m n ng p t"),
    ("ư", "- c k m n ng t"),
    ("y", "- ch m n nh p t"),
    ("ai", "-"),
    ("ao", "-"),
    ("au", "-"),
    ("ay", "-"),
    ("âu", "-"),
    ("ây", "-"),
    ("eo", "-"),
    ("êu", "-"),
    ("ia", "-"),
    ("iu", "-"),
    ("iê", "c k m n ng p t"),
    ("iêu", "-"),
    ("yê", "m n ng t"),
    ("yêu", "-"),
    ("oa", "- c ch m n ng nh p t"),
    ("oă", "c m n ng p t"),
    ("oe", "- m n ng p t"),
    ("oo", "c k n ng"),
    ("oai", "-"),
    ("oao", "-"),
    ("oay", "-"),
    ("oeo", "-"),
    ("oi", "-"),
    ("ôi", "-"),
    ("ơi", "-"),
    ("ua", "-"),
    ("uâ", "n ng t"),
    ("uây", "-"),
    ("uê", "- ch n nh"),
    ("uêu", "-"),
    ("ui", "-"),
    ("uô", "c k m n ng p t"),
    ("uôi", "-"),
    ("uơ", "-"),
    ("uy", "- ch n nh p t"),
    ("uya", "-"),
    ("uyu", "-"),
    ("uyê", "n t"),
    ("ưa", "-"),
    ("ưi", "-"),
    ("ưu", "-"),
    ("ươ", "c k m n ng p t"),
    ("ươi", "-"),
    ("ươu", "-"),
    ("uao", "-"),
    ("uau", "-"),
];

/// Whether the word is a finished Vietnamese syllable: `parse` also accepts one that is only begun,
/// such as `tieng` before its marks.
pub fn is_finished(letters: &[Letter], tone: Tone, foreign: bool) -> bool {
    let Some(shape) = parse(letters, foreign).filter(Shape::has_vowel) else {
        return false;
    };
    let show = |part: &[Letter]| part.iter().map(|l| l.lower().render(Tone::Level)).collect();
    let (initial, vowels, last): (String, String, String) = (
        show(&letters[..shape.vowels]),
        show(&letters[shape.vowels..shape.finals]),
        show(&letters[shape.finals..]),
    );
    let last = if last.is_empty() { "-" } else { &last };
    let allows = |vowels: &str| {
        let rhyme = RHYMES.iter().find(|(known, _)| *known == vowels);
        rhyme.is_some_and(|(_, finals)| finals.split(' ').any(|f| f == last))
    };
    let stopped = !ends_in_stop(letters, shape) || matches!(tone, Tone::Acute | Tone::Dot);
    // `giêng` is `gi` and `iêng` sharing one `i`.
    stopped && (allows(&vowels) || (initial == "gi" && allows(&format!("i{vowels}"))))
}

/// `qu` is always a consonant, and `gi` is one when another vowel follows. A second `i` only draws
/// `gì` out, as in `gìii`.
fn initial_len(bases: &str, letters: &[Letter]) -> usize {
    if bases.starts_with("qu") {
        return 2;
    }
    if bases.starts_with("gi")
        && letters
            .get(2)
            .is_some_and(|l| l.is_vowel() && l.base != 'i')
    {
        return 2;
    }
    letters
        .iter()
        .position(Letter::is_vowel)
        .unwrap_or(letters.len())
}

/// The letter that carries the tone. `modern` puts it on the second vowel in `oà`, `oè`, `uý`.
pub fn tone_position(letters: &[Letter], shape: Shape, modern: bool) -> usize {
    let nucleus = &letters[shape.vowels..shape.finals];
    if let Some(marked) = nucleus.iter().rposition(|l| l.mark != Mark::None) {
        return shape.vowels + marked;
    }
    let bases: String = nucleus.iter().map(|l| l.base).collect();
    let closed = shape.finals < letters.len();
    let offset = match bases.as_str() {
        "uye" => 2,
        "oa" | "oe" | "uy" if !closed => usize::from(modern),
        // Not finished words yet: the vowel that will take the mark also takes the tone.
        "ie" | "ye" | "uo" | "ue" => 1,
        _ if nucleus.len() == 3 => 1,
        _ if nucleus.len() == 2 && closed => 1,
        _ => 0,
    };
    shape.vowels + offset
}

/// Whether `â`, `ê` or `ô` can stand here, so that Telex `khoeo` doesn't become `khôe`.
pub fn circumflex_fits(nucleus: &[Letter], at: usize) -> bool {
    let before = at.checked_sub(1).map_or(' ', |i| nucleus[i].base);
    let after = nucleus.get(at + 1).map_or(' ', |l| l.base);
    let (befores, afters) = match nucleus[at].base {
        'a' => (" u", " uy"),
        'e' => (" iuy", " u"),
        _ => (" u", " i"),
    };
    befores.contains(before) && afters.contains(after)
}

/// Syllables ending in a stop take only the acute and dot tones.
pub fn ends_in_stop(letters: &[Letter], shape: Shape) -> bool {
    let last: String = letters[shape.finals..].iter().map(|l| l.base).collect();
    matches!(last.as_str(), "c" | "ch" | "k" | "p" | "t")
}
