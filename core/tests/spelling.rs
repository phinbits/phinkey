//! Checks typing against Vietnamese spelling itself: every rhyme, typed in every usual order.

mod common;

use common::Field;

/// Every rhyme with the acute tone where the modern style puts it.
const RHYMES: &str = "
    á ái áo áu áy ám án áng ánh ấu ấy ấm ấn ấng ắm ắn ắng
    é éo ém én éng ế ếu ếm ến ếnh í ía íu ím ín ính
    ó ói óm ón óng ố ối ốm ốn ống ớ ới ớm ớn
    ú úa úi úm ún úng ứ ứa ứi ứu ứm ứn ứng ý
    iếm iến iếng iếu oá oái oáo oáy oám oán oáng oánh oắm oắn oắng oé oém oén oéo
    uấn uấng uấy uế uếu uến uếnh uý uýa uýu uýn uýnh uyến
    uối uốm uốn uống ưới ướu ướm ướn ướng";

/// Rhymes ending in c, ch, p or t, which take only two of the tones.
const STOPPED: &str = "
    ác ách áp át ấc ấp ất ắc ắp ắt éc ép ét ếch ếp ết ích íp ít óc óp ót ốc ốp ốt ớp ớt
    úc úp út ức ứt iếc iếp iết oác oách oát oắc oắt oét uất uếch uých uýp uýt uyết uốc uốt
    ước ướp ướt";

const INITIALS: &str = "b c ch d đ g gh gi h k kh l m n ng ngh nh p ph qu r s t th tr v x";

const VOWELS: [&str; 12] = [
    "aáàảãạ",
    "âấầẩẫậ",
    "ăắằẳẵặ",
    "eéèẻẽẹ",
    "êếềểễệ",
    "iíìỉĩị",
    "oóòỏõọ",
    "ôốồổỗộ",
    "ơớờởỡợ",
    "uúùủũụ",
    "ưứừửữự",
    "yýỳỷỹỵ",
];

/// How a method types things: the tones in `VOWELS` order, then the marks.
struct Keys {
    new: fn() -> Field,
    tones: [&'static str; 6],
    mark: fn(char) -> (char, &'static str),
}

const VNI: Keys = Keys {
    new: Field::vni,
    tones: ["", "1", "2", "3", "4", "5"],
    mark: |letter| match letter {
        'â' => ('a', "6"),
        'ê' => ('e', "6"),
        'ô' => ('o', "6"),
        'ơ' => ('o', "7"),
        'ư' => ('u', "7"),
        'ă' => ('a', "8"),
        'đ' => ('d', "9"),
        plain => (plain, ""),
    },
};

const TELEX: Keys = Keys {
    new: Field::telex,
    tones: ["", "s", "f", "r", "x", "j"],
    mark: |letter| match letter {
        'â' => ('a', "a"),
        'ê' => ('e', "e"),
        'ô' => ('o', "o"),
        'ơ' => ('o', "w"),
        'ư' => ('u', "w"),
        'ă' => ('a', "w"),
        'đ' => ('d', "d"),
        plain => (plain, ""),
    },
};

#[derive(Clone, Copy, Debug)]
enum Order {
    /// `tie61ng`: each key right after its letter.
    AtOnce,
    /// `tie6ng1`: the tone last.
    ToneLast,
    /// `tieng61`: the marks and the tone last.
    AllLast,
}

/// The letter without its tone, and the tone.
fn split(letter: char) -> (char, usize) {
    let found = VOWELS.iter().find_map(|row| {
        let tone = row.chars().position(|c| c == letter)?;
        Some((row.chars().next()?, tone))
    });
    found.unwrap_or((letter, 0))
}

fn with_tone(word: &str, tone: usize) -> String {
    let change = |letter| match split(letter) {
        (_, 0) => letter,
        (plain, _) => {
            let row = VOWELS.iter().find(|row| row.starts_with(plain)).unwrap();
            row.chars().nth(tone).unwrap()
        }
    };
    word.chars().map(change).collect()
}

fn keys_for(word: &str, order: Order, keys: &Keys) -> String {
    let (mut typed, mut marks, mut tone) = (String::new(), String::new(), "");
    for letter in word.chars() {
        let (plain, at) = split(letter);
        let (base, mark) = (keys.mark)(plain);
        typed.push(base);
        match order {
            Order::AllLast if !marks.contains(mark) => marks += mark,
            Order::AllLast => {}
            _ => typed += mark,
        }
        if at > 0 {
            tone = keys.tones[at];
            if matches!(order, Order::AtOnce) {
                typed += std::mem::take(&mut tone);
            }
        }
    }
    typed + &marks + tone
}

/// Every rhyme after no consonant, `t` and `th`, and every first consonant with two rhymes.
fn syllables() -> Vec<String> {
    let mut words = Vec::new();
    let mut add = |initial: &str, rhyme: &str, tones: &[usize]| {
        words.extend(
            tones
                .iter()
                .map(|&t| with_tone(&format!("{initial}{rhyme}"), t)),
        );
    };
    for initial in ["", "t", "th"] {
        for rhyme in RHYMES.split_whitespace() {
            add(initial, rhyme, &[0, 1, 2, 3, 4, 5]);
        }
        for rhyme in STOPPED.split_whitespace() {
            add(initial, rhyme, &[1, 5]);
        }
    }
    for initial in INITIALS.split_whitespace() {
        add(initial, "á", &[0, 1, 2, 3, 4, 5]);
        add(initial, "ấn", &[0, 1, 2, 3, 4, 5]);
    }
    words
}

fn assert_none(wrong: &[String]) {
    let sample = wrong[..wrong.len().min(20)].join("\n");
    assert!(wrong.is_empty(), "{} wrong, such as\n{sample}", wrong.len());
}

#[test]
fn every_syllable_comes_out_right_in_every_order() {
    let mut wrong = Vec::new();
    for keys in [VNI, TELEX] {
        let mut field = (keys.new)();
        // Must never touch a word that is spelled right.
        field
            .core
            .set(&["restore_misspelt"], serde_json::json!(true))
            .unwrap();
        for word in syllables() {
            for order in [Order::AtOnce, Order::ToneLast, Order::AllLast] {
                let typed = keys_for(&word, order, &keys);
                field.shown.clear();
                let got = field.type_keys(&format!("{typed} "));
                if got != format!("{word} ") {
                    wrong.push(format!("{typed}: want {word}, got {got}"));
                }
            }
        }
    }
    assert_none(&wrong);
}

#[test]
fn deleting_the_end_of_a_word_and_typing_it_again_gives_the_same_word() {
    let mut field = Field::vni();
    let mut wrong = Vec::new();
    for word in syllables().iter().step_by(7) {
        for kept in 0..word.chars().count() {
            let end: String = word.chars().skip(kept).collect();
            field.shown.clear();
            field.type_keys(&keys_for(word, Order::ToneLast, &VNI));
            field.type_keys(&"<".repeat(end.chars().count()));
            let got = field
                .type_keys(&keys_for(&end, Order::AtOnce, &VNI))
                .to_owned();
            if got != *word {
                wrong.push(format!("{word} from letter {kept}: got {got}"));
            }
            field.key(' ');
        }
    }
    assert_none(&wrong);
}

/// `Field` fails when the core deletes more than was typed.
#[test]
fn random_keys_never_delete_other_text() {
    const KEYS: &[u8] = b"aeiouydtnghcwsfrxjz0123456789 .<<";
    let mut seed = 1_u32;
    for new in [Field::vni, Field::telex] {
        let mut field = new();
        for _ in 0..20_000 {
            seed = seed.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
            let key = char::from(KEYS[(seed >> 16) as usize % KEYS.len()]);
            field.type_keys(key.encode_utf8(&mut [0; 4]));
        }
    }
}
