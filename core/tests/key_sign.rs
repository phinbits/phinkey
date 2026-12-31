//! The key sign in the settings.

use serde_json::{Value, json};
use vkey_core::controller::Controller;
use vkey_core::settings::Icon;

fn temp() -> std::path::PathBuf {
    std::env::temp_dir().join(format!(
        "vkey-key-sign-{}/settings.json",
        std::process::id()
    ))
}

#[test]
fn a_chosen_key_sign_is_read_back_and_one_letter_can_be_changed() {
    let (mut core, problem) = Controller::open(temp());
    assert_eq!(problem, None);
    let keys = serde_json::to_value(Icon::keys()).unwrap();
    assert_eq!(keys["vietnamese"]["background"], "key-red");
    assert_eq!(keys["english"]["background"], "key-blue");
    assert_eq!(
        core.import_settings(&json!({"icon": keys}).to_string()),
        Ok(false)
    );
    core.set(&["icon", "english", "value"], json!("EN"))
        .unwrap();
    let get = |path: &[&str]| core.settings().get(path).unwrap_or(Value::Null);
    assert_eq!(get(&["icon", "english", "background"]), "key-blue");
    assert_eq!(get(&["icon", "vietnamese"]), keys["vietnamese"]);
}

#[test]
fn the_sign_everyone_starts_with_is_the_block() {
    assert_eq!(Icon::default().vietnamese.background, "auto");
    assert!(Icon::default().english.outline);
}
