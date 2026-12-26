//! Changing language with a word on screen: by the shortcut, and by itself.

mod common;

use common::{Field, check};
use serde_json::json;
use vkey_core::controller::Key;
use vkey_core::hotkey::{CTRL, SHIFT};

fn in_english(mut field: Field) -> Field {
    field.core.set_vietnamese(false);
    field
}

fn vni() -> Field {
    in_english(Field::vni().with(&["auto_switch"]))
}

fn telex() -> Field {
    in_english(Field::telex().with(&["auto_switch"]))
}

fn undoing(mut field: Field) -> Field {
    field.core.set(&["undo_hotkey"], json!("esc")).unwrap();
    field
}

fn press_switch(field: &mut Field) {
    field.hold(CTRL | SHIFT);
    field.hold(0);
}

#[test]
fn the_switch_shortcut_converts_the_word_being_typed() {
    for (new, typed, vietnamese) in [
        (Field::vni as fn() -> Field, "xem Vie6t5", "Việt"),
        (Field::vni, "xem d9u7o7", "đươ"),
        (Field::telex, "xem Vieetj", "Việt"),
    ] {
        let mut field = in_english(new());
        field.type_keys(typed);
        press_switch(&mut field);
        assert_eq!(field.shown, format!("xem {vietnamese}"));
        press_switch(&mut field);
        assert_eq!(field.shown, typed);
    }
    let mut field = in_english(Field::vni());
    field.type_keys("tie6n");
    press_switch(&mut field);
    assert_eq!(field.type_keys("g1 "), "tiếng ", "the word goes on");
}

#[test]
fn the_switch_shortcut_leaves_other_text_alone() {
    let mut field = in_english(Field::vni());
    field.type_keys("vie6t5 ");
    press_switch(&mut field);
    assert_eq!(field.shown, "vie6t5 ", "a finished word");
    let mut field = Field::telex();
    field.type_keys("gooogle");
    press_switch(&mut field);
    assert_eq!(field.shown, "google", "a mark the user took off");
    let mut field = Field::vni();
    field.type_keys("a1");
    field.core.key(Key::Jump, 0);
    field.hold(CTRL | SHIFT);
    assert_eq!(field.core.modifiers(0).edit, None);
}

#[test]
fn a_clearly_vietnamese_word_switches() {
    check(
        vni,
        &[
            ("vie6t5 nam1 ", "việt nám "),
            ("Tie6ng1 ", "Tiếng "),
            ("la2 a1 to6i ", "la2 a1 tôi "),
            ("(\"d9i2nh\"), a1 ", "(\"đình\"), á "),
            ("ngu7o7i2\ra1", "người\rá"),
        ],
    );
    check(
        telex,
        &[
            ("vieetj nams ", "việt nám "),
            ("las ddeens, as ", "las đến, á "),
        ],
    );
}

#[test]
fn code_and_english_do_not_switch() {
    let mut field = vni();
    for text in [
        "mp3 b2b covid19 web3 h264 utf8 2026 a11 x86 i18n k8s sha256 ",
        "a1 la2 man2 to6 VIE6T5 vIe6t5 a666 a16 ba123 a11n ",
        "vie6t5.vn x-vie6t5 vie6t5/a a_vie6t5 @vie6t5 vie6t5-a vie6t5",
    ] {
        field.type_keys(text);
        assert!(!field.core.vietnamese(), "{:?}", field.shown);
    }
    let mut field = telex();
    for text in [
        "this was the first reset of these params, there were errors. ",
        "Refer rooms wrong sense aws rwx exe hooks nas cos ddt oo aw ",
    ] {
        field.type_keys(text);
        assert!(!field.core.vietnamese(), "{:?}", field.shown);
    }
}

#[test]
fn it_only_goes_from_english_to_vietnamese_and_only_when_asked() {
    let mut field = in_english(Field::vni());
    assert_eq!(field.type_keys("vie6t5 "), "vie6t5 ", "off by default");
    let mut field = vni();
    field.core.set_vietnamese(true);
    field.type_keys("this is english ");
    assert!(field.core.vietnamese());
}

#[test]
fn an_app_that_is_always_english_never_switches() {
    let mut field = vni();
    let rule = json!({"vietnamese": false, "pinned": true});
    field.core.set(&["apps", "iterm"], rule).unwrap();
    field.core.switch_app("iterm", false);
    assert_eq!(field.type_keys("vie6t5 "), "vie6t5 ");
}

#[test]
fn the_app_remembers_the_switch() {
    let mut field = vni();
    field.core.switch_app("slack", false);
    field.core.set_vietnamese(false);
    field.type_keys("vie6t5 ");
    field.core.switch_app("other", false);
    field.core.switch_app("slack", false);
    assert!(field.core.vietnamese());
}

#[test]
fn undoing_the_switch_brings_back_the_word_and_english() {
    for (typed, want) in [
        ("vie6t5 ~", "vie6t5 "),
        ("vie6t5, na~", "vie6t5, na"),
        ("vie6t5 ~ a1 ", "vie6t5  a1 "),
    ] {
        let mut field = undoing(vni());
        assert_eq!(field.type_keys(typed), want);
        assert!(!field.core.vietnamese());
    }
    let mut field = undoing(vni());
    assert_eq!(field.type_keys("vie6t5\r~"), "việt\r", "it may be sent");
    assert!(!field.core.vietnamese());
}

#[test]
fn typing_on_keeps_the_switch() {
    for (typed, want) in [
        ("vie6t5 a1~", "việt a1"),
        ("vie6t5 na ~", "việt na "),
        ("vie6t5 <~", "vie6t5"),
    ] {
        let mut field = undoing(vni());
        field.type_keys(typed);
        assert!(field.core.vietnamese(), "{typed}");
        assert_eq!(field.shown, want);
    }
}

#[test]
fn a_macro_goes_before_the_switch() {
    let mut field = Field::with_macros(&[("vie6t5", "Việt Nam")]).with(&["auto_switch"]);
    field.core.set_vietnamese(false);
    assert_eq!(field.type_keys("vie6t5 "), "Việt Nam ");
    assert!(!field.core.vietnamese());
}

/// `Field` fails when the core deletes more than was typed.
#[test]
fn random_keys_and_switches_never_delete_other_text() {
    const KEYS: &[u8] = b"aeiouydtnghcwsfrxj123456789 .,(<~#\r";
    let mut seed = 7_u32;
    for new in [vni, telex] {
        let mut field = undoing(new());
        for _ in 0..20_000 {
            seed = seed.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
            match KEYS[(seed >> 16) as usize % KEYS.len()] {
                b'#' => press_switch(&mut field),
                key => {
                    field.type_keys(char::from(key).encode_utf8(&mut [0; 4]));
                }
            }
        }
    }
}
