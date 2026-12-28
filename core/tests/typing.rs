//! What spelling rules alone don't settle. Plain Vietnamese words are covered by `spelling.rs`.

mod common;

use common::{Field, check};
use serde_json::json;
use vkey_core::controller::Key;
use vkey_core::english;
use vkey_core::hotkey::{ALT, CMD, CTRL, ESCAPE, SHIFT};

#[test]
fn spellings_with_a_rule_of_their_own() {
    check(
        Field::vni,
        &[
            ("thuo73", "thuở"),
            ("thu7ong1 thuo7ng1", "thướng thướng"),
            ("gi2", "gì"),
            ("gie6ng1", "giếng"),
            ("quy2", "quỳ"),
            ("giua74", "giữa"),
            ("TIE6NG1", "TIẾNG"),
            ("D9inh", "Đinh"),
        ],
    );
    check(
        Field::telex,
        &[
            ("tw", "tư"),
            ("W", "Ư"),
            ("khoeof", "khoèo"),
            ("ngoao", "ngoao"),
            ("xooong", "xoong"),
        ],
    );
}

#[test]
fn a_horn_and_a_circumflex_do_not_stay_on_ua() {
    check(
        Field::vni,
        &[
            ("chu7a6n chu7an6 chu7a6n1", "chuân chuân chuấn"),
            ("khu7a6y1", "khuấy"),
            ("chu7a66", "chưa6"),
            ("chua67", "chưa"),
            ("chua6n7", "chuân7"),
        ],
    );
    check(
        Field::telex,
        &[
            ("chuwaan chuwaans CHUWAAN", "chuân chuấn CHUÂN"),
            ("chuwaaa chuwaaaa", "chưaa chưaaa"),
            ("chuaaw", "chưa"),
            ("chwaan", "chuân"),
        ],
    );
}

#[test]
fn a_tone_stays_when_its_vowel_is_drawn_out() {
    check(Field::vni, &[("gi2i gi2ii", "gìi gìii")]);
    check(
        Field::telex,
        &[("gifi gifii gifiii", "gìi gìii gìiii"), ("dduwfuu", "đừuu")],
    );
}

#[test]
fn what_is_not_vietnamese_stays_as_typed() {
    check(
        Field::vni,
        &[
            ("mp3 b2b covid19 2026", "mp3 b2b covid19 2026"),
            ("web3 hello1 cat2 1/2", "web3 hello1 cat2 1/2"),
            ("id9 kro6ng", "id9 kro6ng"),
        ],
    );
}

#[test]
fn abbreviations_take_a_stroke() {
    check(Field::vni, &[("VND9 UBKTD9 d9t", "VNĐ UBKTĐ đt")]);
    check(Field::telex, &[("HDD add", "HĐ add")]);
}

#[test]
fn the_same_key_again_undoes_and_another_replaces() {
    check(
        Field::vni,
        &[
            ("a11", "a1"),
            ("duong77", "duong7"),
            ("d99", "d9"),
            ("a113", "a13"),
            ("a12", "à"),
            ("a10", "a"),
            ("a68", "ă"),
            ("uo76", "uô"),
            ("mu7o6n", "muôn"),
        ],
    );
    check(
        Field::telex,
        &[
            ("gooogle", "google"),
            ("ww", "w"),
            ("asz", "a"),
            ("muwoon", "muôn"),
            ("twono<<w", "tư"),
        ],
    );
}

#[test]
fn a_misspelt_word_gets_its_keys_back() {
    let restoring = || Field::telex().with(&["restore_misspelt"]);
    check(
        restoring,
        &[
            ("user windows, ", "user windows, "),
            ("User\r", "User\r"),
            ("ddt VNDD ", "đt VNĐ "),
            ("gooogle ", "google "),
            ("user <", "user"),
        ],
    );
    check(Field::telex, &[("user ", "uẻ ")]);
}

#[test]
fn english_words_get_their_keys_back() {
    let new = || Field::telex().with(&["restore_misspelt", "restore_english", "foreign_initials"]);
    let mut wrong = Vec::new();
    for word in english::WORDS.split_ascii_whitespace() {
        let mut field = new();
        assert_ne!(field.type_keys(word), word, "Telex leaves this word alone");
        if field.type_keys(" ") != format!("{word} ") {
            wrong.push(word);
        }
    }
    assert!(wrong.is_empty(), "{wrong:?}");
    check(new, &[("Test Office car ", "Test Office cả ")]);
    check(
        || Field::telex().with(&["restore_misspelt"]),
        &[("test ", "tét ")],
    );
}

fn undoing(hotkey: &str) -> Field {
    let mut field = Field::vni();
    field.core.set(&["undo_hotkey"], json!(hotkey)).unwrap();
    field
}

#[test]
fn a_shortcut_turns_a_word_back_into_its_keys() {
    check(
        || undoing("esc"),
        &[
            ("viet65~", "viet65"),
            ("viet65~1 a1", "viet651 á"),
            ("d9i ~", "đi "),
        ],
    );
    let mut core = undoing("esc").core;
    let escape = Key::Char(ESCAPE);
    assert!(!core.key(escape, 0).consumed, "nothing to undo");
    core.key(Key::Char('a'), 0);
    assert!(!core.key(escape, 0).consumed, "no marks to undo");
    let mut field = Field::vni();
    field.type_keys("a1");
    assert!(!field.core.key(escape, 0).consumed, "off by default");
}

#[test]
fn a_single_modifier_can_be_the_undo_shortcut() {
    for (name, held) in [
        ("ctrl", CTRL),
        ("alt", ALT),
        ("cmd", CMD),
        ("alt+shift", ALT | SHIFT),
    ] {
        let mut field = undoing(name);
        field.type_keys("viet65");
        assert_eq!(field.core.modifiers(held).edit, None);
        field.hold(0);
        assert_eq!(field.shown, "viet65", "{name}");
    }
    let mut field = undoing("cmd");
    field.type_keys("a1");
    field.hold(CMD);
    field.core.key(Key::Char('c'), CMD);
    assert_eq!(
        field.core.modifiers(0).edit,
        None,
        "Cmd+C is another shortcut"
    );
    let mut field = undoing("ctrl");
    field.type_keys("a1");
    field.hold(CTRL);
    field.hold(CTRL | SHIFT);
    assert!(
        field.core.modifiers(CTRL).switched,
        "Ctrl+Shift still switches"
    );
    assert_eq!(field.core.modifiers(0).edit, None);
}

#[test]
fn borrowed_first_consonants() {
    check(
        || Field::vni().with(&["foreign_initials"]),
        &[("dzo6 kro6ng fa1 zu2 d9ra1", "dzô krông fá zù đrá")],
    );
}

#[test]
fn telex_shorthand_for_horned_letters() {
    let brackets = || Field::telex().with(&["telex_brackets"]);
    check(
        brackets,
        &[
            ("t][ng", "tương"),
            ("m[is", "mới"),
            ("}{ [[ ]]", "ƯƠ [ ]"),
            ("m[<<ma]", "ma]"),
        ],
    );
    check(Field::telex, &[("t][", "t][")]);
    check(
        || Field::telex().with(&["telex_brackets", "auto_capital"]),
        &[("a. [", "a. Ơ"), ("a. [[", "a. ["), ("a. ]]", "a. ]")],
    );
    let mut field = brackets();
    field.core.set(&["telex_w"], json!(false)).unwrap();
    assert_eq!(field.type_keys("w tw tuw"), "w tw tư");
}

#[test]
fn sentences_start_with_a_capital() {
    let capitals = || {
        let mut field = Field::vni().with(&["auto_capital"]);
        field
            .core
            .set(&["macros", "vn"], json!("việt nam"))
            .unwrap();
        field
    };
    check(
        capitals,
        &[
            ("a. d9i! an? \"o. ", "a. Đi! An? \"O. "),
            ("a\ra", "a\rA"),
            ("a.b 3.5 a... a", "a.b 3.5 a... a"),
            ("a. vn vn ", "a. Việt nam việt nam "),
            ("a. b<b", "a. b"),
        ],
    );
    let mut field = capitals();
    field
        .core
        .set(&["apps", "x", "no_capitals"], json!(true))
        .unwrap();
    field.core.switch_app("x", false);
    assert_eq!(field.type_keys("a. a "), "a. a ");
    field.core.switch_app("y", false);
    field.core.set_vietnamese(false);
    assert_eq!(field.type_keys("a. a"), "a. a a. a");
}

#[test]
fn an_app_can_have_its_own_method() {
    let mut field = Field::vni();
    field
        .core
        .set(&["apps", "x", "method"], json!("telex"))
        .unwrap();
    field.core.switch_app("x", false);
    field.type_keys("as ");
    field.core.switch_app("y", false);
    assert_eq!(field.type_keys("a1"), "á á");
}

#[test]
fn without_the_spell_check_any_word_takes_marks() {
    let loose = || {
        let mut field = Field::telex().with(&["restore_misspelt"]);
        field.core.set(&["spell_check"], json!(false)).unwrap();
        field
    };
    check(loose, &[("kroong dzoo tieengs ", "krông dzô tiếng ")]);
}

#[test]
fn the_classic_tone_style() {
    let classic = || {
        let mut field = Field::vni();
        field.core.set(&["modern_tone"], json!(false)).unwrap();
        field
    };
    check(
        classic,
        &[
            ("hoa2 khoe3 thuy1", "hòa khỏe thúy"),
            ("hoa2n quy1", "hoàn quý"),
        ],
    );
}

#[test]
fn without_free_marking_a_mark_follows_its_letter() {
    let strict = || {
        let mut field = Field::vni();
        field.core.set(&["free_marking"], json!(false)).unwrap();
        field
    };
    check(strict, &[("d9i di9 a1n an1", "đi di9 án an1")]);
}

#[test]
fn backspace_goes_back_into_earlier_words() {
    check(
        Field::vni,
        &[
            ("toan1<<i", "toi"),
            ("a11<1", "á"),
            ("viet6 <5", "việt"),
            ("viet6, <<5", "việt"),
            ("a<<<<b", "b"),
            ("ba\r<2", "ba2"),
            ("nam\t<2", "nam2"),
        ],
    );
}

#[test]
fn a_jump_starts_a_new_word() {
    let mut field = Field::vni();
    field.type_keys("a");
    field.core.key(Key::Jump, 0);
    assert_eq!(field.type_keys("1"), "a1");
}

#[test]
fn macros_expand_in_both_languages() {
    let pairs = [
        (":->", "→"),
        (":-", "–"),
        ("tks", "thanks"),
        ("a1", "first"),
        ("a1-b", "both"),
    ];
    let typed = [
        (":-> :- ", "→ – "),
        ("tks, (tks)\r", "thanks, (thanks)\r"),
        ("atks tkss ", "atks tkss "),
        ("a1 a1-b ", "first both "),
        ("tks<s:-> ", "thanks→ "),
        ("a.tks a@b.tks tks. ", "a.tks a@b.tks thanks. "),
    ];
    for vietnamese in [true, false] {
        for (keys, want) in typed {
            let mut field = Field::with_macros(&pairs);
            field.core.set_vietnamese(vietnamese);
            assert_eq!(field.type_keys(keys), want, "vietnamese: {vietnamese}");
        }
    }
}

#[test]
fn english_changes_nothing_when_macros_are_off() {
    let mut field = Field::with_macros(&[("tks", "thanks")]);
    field
        .core
        .set(&["macros_in_english"], json!(false))
        .unwrap();
    field.core.set_vietnamese(false);
    assert_eq!(field.type_keys("d9 tks "), "d9 tks ");
    field.core.set_vietnamese(true);
    field.core.set(&["macros_enabled"], json!(false)).unwrap();
    assert_eq!(field.type_keys("tks "), "d9 tks tks ");
}

#[test]
fn a_word_too_long_to_be_vietnamese_stays_as_typed() {
    let long = "x".repeat(48);
    let same = |keys: &str| (format!("{long}{keys}"), format!("{long}{keys}"));
    let cases = [
        same("a1 "),
        same("d9tks "),
        (format!("{long}ab<<<a1"), format!("{}a1", &long[1..])),
        (
            format!("{long}a1. viet65 tks "),
            format!("{long}a1. việt thanks "),
        ),
    ];
    for (keys, want) in cases {
        let mut field = Field::with_macros(&[("tks", "thanks")]);
        assert_eq!(field.type_keys(&keys), want);
    }
    let mut field = Field::vni();
    field.type_keys(&format!("{long}d"));
    field.core.set_vietnamese(true);
    field.shown.clear();
    assert_eq!(field.type_keys("a1"), "á", "a jump ends the long word");

    let keys = format!("a1{}yz~", &long[1..]);
    let mut field = undoing("esc");
    field.core.set(&["spell_check"], json!(false)).unwrap();
    let before = field.type_keys(&keys[..keys.len() - 1]).to_owned();
    assert!(before.starts_with('á'));
    assert_eq!(field.type_keys("~"), before, "too long to undo");

    // The switch shortcut in the middle of the word.
    let mut field = Field::vni();
    field.type_keys(&format!("{long}d"));
    for mods in [CTRL, CTRL | SHIFT, CTRL, 0, CTRL, CTRL | SHIFT, CTRL, 0] {
        field.hold(mods);
    }
    assert_eq!(field.type_keys("a1"), format!("{long}da1"));
}

#[test]
fn a_long_word_is_remembered_after_it_ends() {
    let long = "x".repeat(50);
    let macros = [("tks", "thanks"), ("vn", "viet nam")];
    for (keys, want) in [
        (".vn ", ".vn "),
        ("@vn ", "@vn "),
        (" <a1", "a1"),
        (" <tks ", "tks "),
        (" <<a1", ""),
    ] {
        let mut field = Field::with_macros(&macros);
        let want = match want {
            "" => format!("{}a1", &long[1..]),
            _ => format!("{long}{want}"),
        };
        assert_eq!(field.type_keys(&format!("{long}{keys}")), want, "{keys}");
    }

    let mut field = Field::vni().with(&["auto_switch"]);
    field.core.set_vietnamese(false);
    let keys = format!("{long}(vie6t5 ");
    assert_eq!(field.type_keys(&keys), keys);
    assert!(!field.core.vietnamese());
}

/// Old words are dropped as typing goes on; the latest ones must still work.
#[test]
fn a_long_text_keeps_its_last_words() {
    let mut field = Field::with_macros(&[("tks", "thanks")]);
    field.type_keys(&"a.".repeat(500));
    field.shown.clear();
    assert_eq!(field.type_keys("viet6 <5 tks "), "việt thanks ");
}
