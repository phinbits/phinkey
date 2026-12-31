mod common;

use common::{Field, temp_path};
use serde_json::json;
use std::fs;
use vkey_core::controller::{Controller, Key};
use vkey_core::hotkey::{ALT, CMD, CTRL, SHIFT};
use vkey_core::settings::{Output, Settings, write_file};

#[test]
fn ctrl_shift_switches_on_release_only_when_alone() {
    let mut core = Field::vni().core;
    assert!(!core.modifiers(CTRL).switched);
    assert!(!core.modifiers(CTRL | SHIFT).switched);
    assert!(
        core.modifiers(SHIFT).switched,
        "letting go of either key switches"
    );
    assert!(!core.modifiers(0).switched);
    assert!(!core.vietnamese());

    core.modifiers(CTRL | SHIFT);
    core.key(Key::Char('t'), CTRL | SHIFT);
    assert!(
        !core.modifiers(0).switched,
        "Ctrl+Shift+T is another shortcut"
    );

    core.modifiers(CTRL | SHIFT);
    core.modifiers(CTRL | SHIFT | ALT);
    assert!(
        !core.modifiers(0).switched,
        "Ctrl+Shift+Alt is another shortcut"
    );
}

#[test]
fn key_shortcuts_are_swallowed() {
    let mut core = Field::vni().core;
    core.set(&["switch_hotkey"], json!("cmd+shift+z")).unwrap();
    let outcome = core.key(Key::Char('Z'), CMD | SHIFT);
    assert!(outcome.consumed && outcome.switched && !core.vietnamese());
    assert!(!core.key(Key::Char('z'), CMD).consumed);
    core.modifiers(CTRL | SHIFT);
    assert!(!core.modifiers(0).switched, "the old shortcut is gone");
}

#[test]
fn either_shortcut_switches() {
    let mut core = Field::vni().core;
    core.set(&["switch_hotkey_2"], json!("cmd+space")).unwrap();
    assert!(core.key(Key::Char(' '), CMD).switched && !core.vietnamese());
    core.modifiers(CTRL | SHIFT);
    assert!(core.modifiers(0).switched && core.vietnamese());
    core.set(&["switch_hotkey_2"], json!("ctrl+shift")).unwrap();
    core.modifiers(CTRL | SHIFT);
    assert!(
        core.modifiers(0).switched && !core.vietnamese(),
        "both the same switch once"
    );
}

#[test]
fn all_settings_can_be_replaced() {
    let mut core = Field::vni().core;
    core.set(&["macros", "old"], json!("x")).unwrap();
    let mut other = core.settings().get(&[]).unwrap();
    other["macros"] = json!({"new": "y"});
    assert_eq!(core.import_settings(&other.to_string()), Ok(false));
    assert_eq!(core.settings().get(&["macros"]), Some(json!({"new": "y"})));
    for bad in [json!(null), json!([])] {
        assert!(core.import_settings(&bad.to_string()).is_err());
    }
    // An empty path is no setting.
    assert!(core.set(&[], json!({})).is_err());
    assert_eq!(core.settings().macros["new"], "y");
}

#[test]
fn bad_settings_are_refused_and_change_nothing() {
    let mut core = Field::vni().core;
    for (path, value) in [
        (vec!["switch_hotkey"], json!("shift")),
        (vec!["switch_hotkey"], json!("esc")),
        (vec!["undo_hotkey"], json!("ctrl+shift")),
        (vec!["switch_hotkey"], json!("a")),
        (vec!["switch_hotkey"], json!("ctrl+shift++")),
        (vec!["switch_hotkey"], json!("ctrl+\u{F700}")),
        (vec!["apps", "x", "delay_ms"], json!(5000)),
        (vec!["method"], json!("morse")),
        (vec!["no_such_setting"], json!(1)),
        (vec!["icon", "vietnamese", "kind"], json!("video")),
    ] {
        assert!(core.set(&path, value).is_err(), "{path:?}");
    }
    assert_eq!(core.settings().switch_hotkey, "ctrl+shift");
}

#[test]
fn a_setting_that_is_not_about_typing_leaves_the_word_alone() {
    let mut field = Field::vni();
    field.type_keys("d");
    let icon = ["icon", "vietnamese", "value"];
    field.core.set(&icon, json!("d")).unwrap();
    assert_eq!(field.type_keys("9"), "đ");
}

#[test]
fn a_rule_for_the_app_in_front_works_at_once() {
    let mut core = Field::vni().core;
    core.switch_app("iterm", false);
    let rule = json!({"vietnamese": false, "pinned": true});
    core.set(&["apps", "iterm"], rule).unwrap();
    assert!(!core.vietnamese());
}

#[test]
fn plus_can_be_a_shortcut_key() {
    let mut core = Field::vni().core;
    core.set(&["switch_hotkey"], json!("ctrl+plus")).unwrap();
    assert!(core.key(Key::Char('+'), CTRL).switched);
}

#[test]
fn a_file_from_another_version_keeps_what_is_known() {
    let path = temp_path();
    let text = r#"{"method": "telex", "later": 1, "apps": {"x": {"later": 1, "pinned": true}}}"#;
    write_file(&path, text).unwrap();
    let (core, problem) = Controller::open(path.clone());
    // What was kept of the file, to tell the user.
    assert_eq!(problem.as_deref(), Some("settings.json.broken1"));
    assert!(core.settings().apps["x"].pinned);
    assert_eq!(core.settings().get(&["method"]), Some(json!("telex")));
    fs::remove_dir_all(path.parent().unwrap()).unwrap();
}

/// A folder in place of the file can't be read, and the folder it is in can't be written.
#[cfg(unix)]
#[test]
fn a_file_that_cannot_be_moved_aside_is_never_overwritten() {
    use std::os::unix::fs::PermissionsExt;
    let path = temp_path();
    let folder = path.parent().unwrap();
    write_file(&path, "{oops").unwrap();
    fs::set_permissions(folder, fs::Permissions::from_mode(0o500)).unwrap();
    let (mut core, problem) = Controller::open(path.clone());
    fs::set_permissions(folder, fs::Permissions::from_mode(0o700)).unwrap();
    assert!(problem.is_some());
    core.set(&["method"], json!("telex")).unwrap();
    assert_eq!(core.take_unsaved(), None);
    fs::remove_dir_all(folder).unwrap();
}

#[test]
fn each_app_keeps_its_language() {
    let mut core = Field::vni().core;
    core.switch_app("com.Slack", false);
    core.set_vietnamese(false);
    assert!(
        core.switch_app("com.notes", false),
        "a new app starts in Vietnamese"
    );
    assert!(core.switch_app("com.slack", false));
    assert!(!core.vietnamese());
}

#[test]
fn a_pinned_app_forgets_a_temporary_switch() {
    let mut core = Field::vni().core;
    core.set(
        &["apps", "iterm"],
        json!({"vietnamese": false, "pinned": true}),
    )
    .unwrap();
    core.switch_app("iterm", false);
    core.set_vietnamese(true);
    core.switch_app("other", false);
    core.switch_app("iterm", false);
    assert!(!core.vietnamese());
}

#[test]
fn without_app_memory_the_language_is_shared() {
    let mut core = Field::vni().core;
    core.set(&["per_app_memory"], json!(false)).unwrap();
    core.switch_app("a", false);
    core.set_vietnamese(false);
    core.switch_app("b", false);
    assert!(!core.vietnamese());
    assert!(core.settings().apps.is_empty());
}

#[test]
fn a_pinned_app_does_not_change_the_shared_language() {
    let mut core = Field::vni().core;
    core.set(&["per_app_memory"], json!(false)).unwrap();
    core.set(
        &["apps", "iterm"],
        json!({"vietnamese": false, "pinned": true}),
    )
    .unwrap();
    core.switch_app("slack", false);
    core.switch_app("iterm", false);
    assert!(!core.vietnamese());
    core.switch_app("slack", false);
    assert!(core.vietnamese());
}

#[test]
fn output_depends_on_the_app() {
    let mut core = Field::vni().core;
    core.switch_app("com.vivaldi.vivaldi.app.abc", true);
    assert_eq!(core.output(), (Output::Guard, 0));
    core.switch_app("com.mitchellh.ghostty", false);
    assert_eq!(core.output(), (Output::Backspace, 0));
    core.set(
        &["apps", "com.mitchellh.ghostty"],
        json!({"output": "select", "delay_ms": 5}),
    )
    .unwrap();
    assert_eq!(core.output(), (Output::Select, 5));
}

#[test]
fn settings_survive_a_restart() {
    let path = temp_path();
    let (mut core, _) = Controller::open(path.clone());
    core.set(&["macros", ":->"], json!("→")).unwrap();
    core.set(&["icon", "vietnamese", "value"], json!("VI"))
        .unwrap();
    core.set(&["macros", "gone"], json!("x")).unwrap();
    core.set(&["macros", "gone"], json!(null)).unwrap();
    write_file(&path, &core.take_unsaved().unwrap()).unwrap();
    assert_eq!(core.take_unsaved(), None);
    let (core, problem) = Controller::open(path.clone());
    assert_eq!(problem, None);
    assert_eq!(core.settings().get(&["macros"]), Some(json!({":->": "→"})));
    assert_eq!(core.settings().icon.vietnamese.value, "VI");
    fs::remove_dir_all(path.parent().unwrap()).unwrap();
}

#[test]
fn a_new_install_types_telex_and_keeps_english_words() {
    let (core, _) = Controller::open(temp_path());
    assert!(core.settings().start_at_login);
    let mut field = Field {
        core,
        shown: String::new(),
    };
    let typed = "tieengs vieetj test windows password ";
    assert_eq!(field.type_keys(typed), "tiếng việt test windows password ");
}

#[test]
fn a_broken_file_is_kept_aside() {
    let path = temp_path();
    fs::create_dir_all(path.parent().unwrap()).unwrap();
    fs::write(&path, "{oops").unwrap();
    let (core, problem) = Controller::open(path.clone());
    assert!(problem.unwrap().contains("không hợp lệ"));
    assert_eq!(
        core.settings().switch_hotkey,
        Settings::default().switch_hotkey
    );
    assert_eq!(
        fs::read_to_string(format!("{}.broken1", path.display())).unwrap(),
        "{oops"
    );
    fs::remove_dir_all(path.parent().unwrap()).unwrap();
}

#[test]
fn macro_files_of_evkey_and_unikey() {
    let mut core = Field::vni().core;
    let file = "Không được xoá dòng này<<<version=3>>>\n:->||→\r\nabbr||a||b\n\n";
    assert_eq!(core.import_macros(file), 2);
    assert_eq!(
        core.settings().get(&["macros"]),
        Some(json!({":->": "→", "abbr": "a||b"}))
    );
    let file = "\u{feff};DO NOT DELETE THIS LINE*** version=1 ***\nvn:Việt Nam\nurl:http://a.b\n";
    assert_eq!(core.import_macros(file), 2);
    assert_eq!(core.settings().macros["url"], "http://a.b");
    let tricky = "or:||\nvn:Việt Nam\nrun:x\ry\nnone:\nko:không\n";
    assert_eq!(core.import_macros(tricky), 4);
    assert_eq!(core.settings().macros["or"], "||");
    assert_eq!(core.settings().macros["run"], "xy", "a stray \\r is Enter");
}
