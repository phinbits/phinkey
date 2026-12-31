//! Settings written by a newer version.

use serde_json::{Value, json};
use std::fs;
use std::path::PathBuf;
use vkey_core::controller::{Controller, Opened};

struct Folder(PathBuf);

impl Folder {
    fn new(name: &str) -> Folder {
        let path =
            std::env::temp_dir().join(format!("vkey-versions-{name}-{}", std::process::id()));
        fs::create_dir_all(&path).unwrap();
        Folder(path)
    }

    fn file(&self, content: &str) -> PathBuf {
        let path = self.0.join("settings.json");
        fs::write(&path, content).unwrap();
        path
    }

    fn copy(&self, number: u32) -> Option<String> {
        fs::read_to_string(self.0.join(format!("settings.json.broken{number}"))).ok()
    }
}

impl Drop for Folder {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

fn newer() -> Value {
    json!({
        "method": "vni",
        "modern_tone": "sometimes",
        "a_new_setting": true,
        "a_new_group": {"one": 1},
        "switch_hotkey": "hyper+z",
        "apps": {
            "a.app": {"output": "teleport", "delay_ms": 5, "new_rule": 1, "no_capitals": true},
            "b.app": "something else",
            "c.app": {"vietnamese": false}
        },
        "macros": {"vn": "Việt Nam", "new": {"kind": "snippet"}},
        "icon": {"vietnamese": {"value": "X", "kind": "video"}}
    })
}

fn get(controller: &Controller, path: &[&str]) -> Value {
    controller.settings().get(path).unwrap_or(Value::Null)
}

fn check_the_readable_part(controller: &Controller) {
    assert_eq!(get(controller, &["method"]), "vni");
    assert_eq!(get(controller, &["apps", "a.app", "delay_ms"]), 5);
    assert_eq!(get(controller, &["apps", "a.app", "no_capitals"]), true);
    assert_eq!(get(controller, &["apps", "c.app", "vietnamese"]), false);
    assert_eq!(get(controller, &["apps", "b.app"]), Value::Null);
    assert_eq!(get(controller, &["macros"]), json!({"vn": "Việt Nam"}));
    assert_eq!(get(controller, &["icon", "vietnamese", "value"]), "X");
    assert_eq!(get(controller, &["a_new_setting"]), Value::Null);
}

#[test]
fn an_import_leaves_what_it_cant_read_as_it_was() {
    let folder = Folder::new("import");
    let (mut controller, _) = Controller::open(folder.0.join("settings.json"));
    controller.set(&["modern_tone"], json!(false)).unwrap();
    controller.set(&["switch_hotkey"], json!("alt+z")).unwrap();
    controller
        .set(&["apps", "a.app", "output"], json!("select"))
        .unwrap();
    controller.set(&["free_marking"], json!(false)).unwrap();
    assert_eq!(controller.import_settings(&newer().to_string()), Ok(true));
    check_the_readable_part(&controller);
    assert_eq!(get(&controller, &["modern_tone"]), false);
    assert_eq!(get(&controller, &["switch_hotkey"]), "alt+z");
    assert_eq!(get(&controller, &["apps", "a.app", "output"]), "select");
    // Left out of the file, so back to its default, as always.
    assert_eq!(get(&controller, &["free_marking"]), true);
}

#[test]
fn a_file_of_this_version_is_taken_whole() {
    let folder = Folder::new("same");
    let (mut controller, _) = Controller::open(folder.0.join("settings.json"));
    assert_eq!(
        controller.import_settings(r#"{"method":"vni","macros":{}}"#),
        Ok(false)
    );
}

#[test]
fn what_is_no_settings_file_is_refused() {
    let folder = Folder::new("refused");
    let (mut controller, _) = Controller::open(folder.0.join("settings.json"));
    controller.set(&["method"], json!("vni")).unwrap();
    for bad in ["", "{", "[]", "1", "\"text\""] {
        assert!(controller.import_settings(bad).is_err(), "{bad}");
        assert_eq!(get(&controller, &["method"]), "vni");
    }
}

#[test]
fn a_start_takes_what_it_can_and_keeps_a_copy() {
    let folder = Folder::new("start");
    let content = newer().to_string();
    let path = folder.file(&content);
    let (mut controller, problem) = Controller::open(path.clone());
    // Told once, with the name of the copy.
    assert_eq!(controller.opened(), Opened::Skipped);
    assert_eq!(problem.as_deref(), Some("settings.json.broken1"));
    check_the_readable_part(&controller);
    // What it can't read is at its default.
    assert_eq!(get(&controller, &["modern_tone"]), true);
    assert_eq!(get(&controller, &["switch_hotkey"]), "ctrl+shift");
    // The file is where it was, and a copy is made before anything writes over it.
    assert_eq!(fs::read_to_string(&path).unwrap(), content);
    assert_eq!(folder.copy(1), Some(content.clone()));
    controller.set(&["method"], json!("telex")).unwrap();
    assert!(controller.take_unsaved().is_some());
}

#[test]
fn the_next_start_says_nothing_again() {
    let folder = Folder::new("again");
    let path = folder.file(&newer().to_string());
    drop(Controller::open(path.clone()));
    let (controller, problem) = Controller::open(path);
    assert_eq!((controller.opened(), problem), (Opened::Whole, None));
    assert_eq!(folder.copy(2), None);
}

#[cfg(unix)]
#[test]
fn without_a_copy_the_file_is_left_alone() {
    use std::os::unix::fs::PermissionsExt;
    let folder = Folder::new("locked");
    let path = folder.file(&newer().to_string());
    let allow = |mode| fs::set_permissions(&folder.0, fs::Permissions::from_mode(mode)).unwrap();
    allow(0o500);
    let (mut controller, problem) = Controller::open(path);
    allow(0o700);
    assert_eq!(controller.opened(), Opened::Kept);
    assert!(problem.is_some());
    check_the_readable_part(&controller);
    controller.set(&["method"], json!("telex")).unwrap();
    assert_eq!(controller.take_unsaved(), None);
}

#[test]
fn a_file_read_whole_gets_no_copy() {
    let folder = Folder::new("whole");
    let (_, problem) = Controller::open(folder.file(r#"{"method":"vni"}"#));
    assert_eq!((problem, folder.copy(1)), (None, None));
}

#[test]
fn a_broken_file_is_still_put_aside() {
    for (name, broken) in [("cut", "{\"method\":"), ("list", "[1]")] {
        let folder = Folder::new(name);
        let path = folder.file(broken);
        let (controller, problem) = Controller::open(path.clone());
        assert!(problem.is_some() && !path.exists());
        assert_eq!(folder.copy(1).as_deref(), Some(broken));
        assert_eq!(get(&controller, &["method"]), "telex");
    }
}
