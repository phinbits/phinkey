//! Uses the window as a person does, in memory and against a stand-in for PhinKey.

use std::fs;

use rune::{Env, Key, KeyEvent, Mods, Runtime};
use serde_json::{Value, json};

use crate::state::{State, Tab};
use crate::{agent, page};

struct Window(Runtime<State>);

impl Window {
    fn open(tab: Tab) -> Window {
        let mut state = State::sample();
        state.show(tab);
        let mut window = Window(Runtime::new(
            state,
            page::view,
            (page::WIDTH, 900.0),
            Env::new(false, 1.0),
        ));
        window.settle();
        window
    }

    fn settle(&mut self) {
        for _ in 0..3 {
            self.0.frame(0.5);
        }
    }

    fn click(&mut self, key: &str) {
        let (x, y) = self.0.find(key).unwrap_or_else(|| panic!("no {key}"));
        self.0.pointer_down(x, y);
        self.0.pointer_up(x, y);
        self.settle();
    }

    /// The page sees every key before the controls do, as `main` sets it up.
    fn press(&mut self, key: Key) {
        let event = KeyEvent {
            key,
            mods: Mods::default(),
        };
        let mut taken = false;
        self.0.update(|state, tx| taken = state.on_key(&event, tx));
        if !taken {
            self.0.key(event);
        }
        self.settle();
    }

    fn write(&mut self, text: &str) {
        for letter in text.chars() {
            self.press(Key::Text(letter.into()));
        }
    }

    fn pick(&mut self, choice: &str) {
        self.0.resolve_popup(Some(choice)).expect("an open menu");
        self.settle();
    }

    fn shows(&self, key: &str) -> bool {
        self.0.find(key).is_some()
    }
}

/// What PhinKey holds, not the copy in the window.
fn saved(path: &str) -> Value {
    let settings = agent::read().map(|read| read.settings);
    settings
        .expect("settings")
        .pointer(path)
        .cloned()
        .unwrap_or_default()
}

#[test]
fn updates_are_offered_only_by_a_build_that_can_update() {
    let mut window = Window::open(Tab::System);
    assert!(!window.shows("check_updates"));
    window.0.update(|state, _| state.can_update = true);
    window.settle();
    window.click("check_updates");
    assert_eq!(saved("/check_updates"), json!(true));
}

#[test]
fn a_long_shortcut_moves_no_neighbour() {
    let mut window = Window::open(Tab::Typing);
    let place = |window: &Window, key| window.0.find(key).unwrap_or_else(|| panic!("no {key}"));
    let (undo, field) = (
        place(&window, "undo_hotkey"),
        place(&window, "switch_hotkey"),
    );
    window.0.update(|state, _| {
        state.set("switch_hotkey", json!("ctrl+alt+shift+cmd+z"));
    });
    window.settle();
    assert_eq!(place(&window, "undo_hotkey").0, undo.0);
    // Its middle moves down when it grows for more lines.
    assert!(place(&window, "switch_hotkey").1 > field.1);
}

#[test]
fn a_macro_is_added_renamed_and_deleted() {
    let mut window = Window::open(Tab::Macros);
    window.click("button-Thêm");
    window.write("hn");
    window.click("macro-text");
    window.write("Hà Nội");
    window.press(Key::Enter);
    assert_eq!(saved("/macros/hn"), "Hà Nội");
    assert!(!window.shows("button-Lưu"));

    window.click("hn/edit");
    window.write("i");
    window.press(Key::Enter);
    let names = ["/macros/hn", "/macros/hni"].map(saved);
    assert!(
        names.iter().filter(|text| **text == "Hà Nội").count() == 1,
        "{names:?}"
    );

    window.click("ko/remove");
    assert_eq!(saved("/macros/ko"), "không");
    window.click("Xoá");
    assert_eq!(saved("/macros/ko"), Value::Null);
}

#[test]
fn escape_leaves_a_macro_as_it_was() {
    let mut window = Window::open(Tab::Macros);
    window.click("vn/edit");
    window.write("x");
    window.press(Key::Escape);
    assert!(!window.shows("button-Lưu"));
    assert_eq!(saved("/macros/vn"), "Việt Nam");
}

#[test]
fn an_app_gets_its_own_language_and_method() {
    let mut window = Window::open(Tab::Apps);
    window.click("popup-Ngôn ngữ của com.googlecode.iterm2");
    window.pick("vietnamese");
    assert_eq!(saved("/apps/com.googlecode.iterm2/vietnamese"), true);

    window.click("com.google.chrome/more");
    window.click("options-com.google.chrome/vni");
    assert_eq!(saved("/apps/com.google.chrome/method"), "vni");
    window.click("popup-Nghỉ giữa các phím");
    window.pick("20");
    assert_eq!(saved("/apps/com.google.chrome/delay_ms"), 20);

    window.click("com.google.chrome/remove");
    assert_eq!(saved("/apps/com.google.chrome"), Value::Null);
    assert!(!window.shows("com.google.chrome/more"));
}

#[test]
fn an_icon_is_made_step_by_step() {
    let mut window = Window::open(Tab::System);
    window.click("button-Tuỳ chỉnh…");
    window.click("icon-value");
    window.write("N");
    window.press(Key::Enter);
    // The caret is where the click landed.
    let typed = saved("/icon/vietnamese/value");
    assert!(typed == "VN" || typed == "NV", "{typed}");
    window.click("outline");
    assert_eq!(saved("/icon/vietnamese/outline"), true);
    assert_eq!(saved("/icon/vietnamese/background"), "");
}

#[test]
fn the_welcome_offers_the_icons_too() {
    let mut window = Window::open(Tab::Typing);
    assert!(!window.shows("Phím"));
    window.0.update(|state, _| state.is_first_start = true);
    window.settle();
    window.click("Phím");
    assert_eq!(saved("/icon/vietnamese/background"), "key-red");
}

#[test]
fn a_picked_picture_is_kept_in_the_settings() {
    let folder = std::env::temp_dir().join(format!("phinkey-picture-{}", std::process::id()));
    fs::create_dir_all(&folder).unwrap();
    let path = folder.join("dot.svg");
    let svg = r#"<svg xmlns="http://www.w3.org/2000/svg" width="8" height="8"><circle cx="4" cy="4" r="3"/></svg>"#;
    fs::write(&path, svg).unwrap();
    let mut window = Window::open(Tab::System);
    window.click("button-Tuỳ chỉnh…");
    window.click("image");
    window.click("button-Chọn ảnh…");
    window
        .0
        .resolve_file_dialog(Some(path))
        .expect("an open dialog");
    window.settle();
    let value = saved("/icon/vietnamese/value");
    assert!(vkey_core::picture::png(value.as_str().unwrap()).is_some());
    assert_eq!(saved("/icon/vietnamese/foreground"), "auto");
    window.click("Màu của ảnh");
    assert_eq!(saved("/icon/vietnamese/foreground"), "");
    window.click("text");
    assert_eq!(saved("/icon/vietnamese/value"), "V");
    fs::remove_dir_all(&folder).unwrap();
}

#[test]
fn a_ready_made_icon_is_not_overwritten_by_the_open_editor() {
    for (kind, tile, value) in [("image", "Phím", "V"), ("text", "Viền", "VN")] {
        let mut window = Window::open(Tab::System);
        window.click("button-Tuỳ chỉnh…");
        window.click(kind);
        window.click(tile);
        window.0.update(|state, _| state.show(Tab::Typing));
        window.settle();
        assert_eq!(saved("/icon/vietnamese/value"), value, "{tile}");
        agent::set(&["icon"], &State::sample().all()["icon"]).unwrap();
    }
}

#[test]
fn an_icon_that_changes_elsewhere_fills_the_open_editor() {
    let mut window = Window::open(Tab::System);
    window.click("button-Tuỳ chỉnh…");
    // As the menu or an import does.
    let mut next = saved("/icon/vietnamese");
    next["value"] = json!("VI");
    agent::set(&["icon", "vietnamese"], &next).unwrap();
    window.0.update(|state, _| {
        state.follow(agent::read());
        assert_eq!(state.icon.value.text, "VI");
        state.show(Tab::Typing);
    });
    assert_eq!(saved("/icon/vietnamese/value"), "VI");
}

#[test]
fn the_key_sign_is_chosen_and_keeps_its_key_when_a_letter_changes() {
    let mut window = Window::open(Tab::System);
    window.click("Khối");
    assert_eq!(saved("/icon/vietnamese/background"), "auto");
    window.click("Phím");
    assert_eq!(saved("/icon/vietnamese/background"), "key-red");
    assert_eq!(saved("/icon/english/background"), "key-blue");
    assert_eq!(saved("/icon/english/value"), "E");
}

#[test]
fn an_import_says_that_something_was_skipped() {
    let folder = std::env::temp_dir().join(format!("phinkey-newer-{}", std::process::id()));
    fs::create_dir_all(&folder).unwrap();
    let path = folder.join("settings.json");
    fs::write(&path, json!({"macros": {}, "a_new_setting": 1}).to_string()).unwrap();
    let mut window = Window::open(Tab::System);
    window.click("button-Nhập…");
    window
        .0
        .resolve_file_dialog(Some(path))
        .expect("an open dialog");
    window.settle();
    window.click("button-Thay");
    let mut message = String::new();
    window.0.update(|state, _| {
        message = state
            .message
            .as_ref()
            .map_or_else(String::new, |m| m.text.clone());
    });
    assert!(message.contains("được bỏ qua"), "{message}");
    fs::remove_dir_all(&folder).unwrap();
}

#[test]
fn settings_are_replaced_only_after_a_yes() {
    let folder = std::env::temp_dir().join(format!("phinkey-import-{}", std::process::id()));
    fs::create_dir_all(&folder).unwrap();
    let path = folder.join("settings.json");
    fs::write(
        &path,
        json!({"macros": {"a": "b"}, "method": "telex"}).to_string(),
    )
    .unwrap();
    let mut window = Window::open(Tab::System);
    for (answer, method) in [("button-Huỷ", "vni"), ("button-Thay", "telex")] {
        window.click("button-Nhập…");
        window
            .0
            .resolve_file_dialog(Some(path.clone()))
            .expect("an open dialog");
        window.settle();
        assert_eq!(saved("/method"), "vni");
        window.click(answer);
        assert_eq!(saved("/method"), method);
    }
    fs::remove_dir_all(&folder).unwrap();
}
