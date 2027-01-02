//! Uses the window as a person does, in memory and against a stand-in for PhinKey.

use std::fs;

use rune::{Env, Key, KeyEvent, Mods, Runtime, WheelEvent};
use serde_json::{Value, json};

use crate::platform::Platform;
use crate::state::{State, Tab};
use crate::update::Update;
use crate::{agent, page};

struct Window(Runtime<State>);

impl Window {
    fn open(tab: Tab) -> Window {
        Self::open_for(tab, Platform::current())
    }

    fn open_for(tab: Tab, platform: Platform) -> Window {
        let mut state = State::sample();
        state.platform = platform;
        state.show(tab);
        let mut window = Window(Runtime::new(
            state,
            page::view,
            (page::WIDTH, 900.0),
            Env::new(false, 1.0),
        ));
        window.0.set_system_reduced_motion(false);
        window.settle();
        window
    }

    fn settle(&mut self) {
        for _ in 0..3 {
            self.0.frame(0.5);
        }
    }

    fn step_still(&mut self, action: &str) {
        self.0.frame(0.016);
        assert!(
            !self.0.animating(),
            "unexpected animation on Windows after {action} (next_wake={:?})",
            self.0.next_wake()
        );
    }

    fn hover_still(&mut self, key: &str) {
        let (x, y) = self.0.find(key).unwrap_or_else(|| panic!("no {key}"));
        self.0.pointer_move(x, y);
        self.step_still(&format!("hover enter {key}"));
        self.0.pointer_leave();
        self.step_still(&format!("hover leave {key}"));
    }

    fn click_still(&mut self, key: &str) {
        let (x, y) = self.0.find(key).unwrap_or_else(|| panic!("no {key}"));
        self.0.pointer_move(x, y);
        self.step_still(&format!("hover before click {key}"));
        self.0.pointer_down(x, y);
        self.step_still(&format!("pointer down {key}"));
        self.0.pointer_up(x, y);
        self.step_still(&format!("pointer up {key}"));
    }

    /// For a click that moves content. What is under the pointer changes, so Rune takes one more
    /// frame to hover it; the next one must be still.
    fn click_that_moves_content(&mut self, key: &str) {
        let (x, y) = self.0.find(key).unwrap_or_else(|| panic!("no {key}"));
        self.0.pointer_move(x, y);
        self.step_still(&format!("hover before click {key}"));
        self.0.pointer_down(x, y);
        self.step_still(&format!("pointer down {key}"));
        self.0.pointer_up(x, y);
        self.0.frame(0.016);
        self.step_still(&format!("pointer up {key}"));
        self.0.pointer_leave();
        self.step_still(&format!("pointer leave {key}"));
    }

    fn click(&mut self, key: &str) {
        let (x, y) = self.0.find(key).unwrap_or_else(|| panic!("no {key}"));
        self.0.pointer_down(x, y);
        self.0.pointer_up(x, y);
        self.settle();
    }

    /// Enough macros and apps for both lists to scroll.
    fn fill_lists(&mut self) {
        self.0.update(|state, _| {
            let mut macros = serde_json::Map::new();
            for i in 0..15 {
                macros.insert(format!("m{i:02}"), json!(format!("Macro {i}")));
            }
            state.change(&["macros"], Value::Object(macros));
            let mut apps = state.get("apps").as_object().cloned().unwrap_or_default();
            for i in 0..12 {
                apps.insert(
                    format!("app{i:02}.exe"),
                    json!({"vietnamese": true, "pinned": true}),
                );
            }
            state.change(&["apps"], Value::Object(apps));
        });
        self.settle();
    }

    /// The page sees every key before the controls do, as `main` sets it up.
    fn send_key(&mut self, key: Key) {
        let event = KeyEvent {
            key,
            mods: Mods::default(),
        };
        let mut taken = false;
        self.0.update(|state, tx| taken = state.on_key(&event, tx));
        if !taken {
            self.0.key(event);
        }
    }

    fn press(&mut self, key: Key) {
        self.send_key(key);
        self.settle();
    }

    fn press_still(&mut self, key: Key, action: &str) {
        self.send_key(key);
        self.step_still(action);
    }

    fn write(&mut self, text: &str) {
        for letter in text.chars() {
            self.press(Key::Text(letter.into()));
        }
    }

    fn write_still(&mut self, text: &str, action: &str) {
        for letter in text.chars() {
            self.press_still(Key::Text(letter.into()), action);
        }
    }

    fn pick(&mut self, choice: &str) {
        self.0.resolve_popup(Some(choice)).expect("an open menu");
        self.settle();
    }

    fn shows(&self, key: &str) -> bool {
        self.0.find(key).is_some()
    }

    /// Has the window read what PhinKey now says of updates.
    fn hear(&mut self, update: Value) {
        agent::fake::say_update(update);
        self.0.update(|state, _| {
            state.follow(agent::read());
        });
        self.settle();
    }

    /// Every text and name on the page.
    fn names(&self) -> Vec<String> {
        let elements = self.0.elements().into_iter();
        elements
            .flat_map(|element| [element.text, element.accessible_name])
            .flatten()
            .collect()
    }

    fn is_disabled(&self, key: &str) -> bool {
        let mut elements = self.0.elements().into_iter();
        let found = elements.find(|element| element.key.as_deref() == Some(key));
        found.unwrap_or_else(|| panic!("no {key}")).disabled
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
    window.hear(Value::Null);
    assert!(window.names().contains(&"PhinKey 0.1.0".to_owned()));
    assert!(!window.shows("check_updates"));
    assert!(!window.shows("button-Kiểm tra bản mới"));
    window.hear(json!({"state": "idle"}));
    window.click("check_updates");
    assert_eq!(saved("/check_updates"), json!(true));
}

/// The state, what is said of it, and its buttons with what each sends.
type UpdateCase = (
    &'static str,
    Option<&'static str>,
    &'static [(&'static str, Option<&'static str>)],
);

const UPDATE_CASES: &[UpdateCase] = &[
    ("idle", None, &[("Kiểm tra bản mới", Some("check_update"))]),
    (
        "checking",
        Some("Đang kiểm tra…"),
        &[("Kiểm tra bản mới", None)],
    ),
    (
        "latest",
        Some("Đã là bản mới nhất"),
        &[("Kiểm tra lại", Some("check_update"))],
    ),
    (
        "check_failed",
        Some("Chưa kiểm tra được"),
        &[("Thử lại", Some("check_update"))],
    ),
    (
        "available",
        Some("Có bản 0.2.0"),
        &[
            ("Xem thay đổi", Some("open_releases")),
            ("Cập nhật", Some("install_update")),
        ],
    ),
    (
        "installing",
        Some("Đang tải bản 0.2.0…"),
        &[("Cập nhật", None)],
    ),
    (
        "ready",
        Some("Bản 0.2.0 đã sẵn sàng, sẽ tự cài khi đóng cửa sổ này."),
        &[("Khởi động lại", Some("restart_update"))],
    ),
    (
        "restarting",
        Some("Đang khởi động lại…"),
        &[("Khởi động lại", None)],
    ),
    (
        "install_failed",
        Some("Chưa cập nhật được"),
        &[
            ("Mở trang tải về", Some("open_releases")),
            ("Thử lại", Some("install_update")),
        ],
    ),
    (
        "cannot_replace",
        Some("Không thay được ứng dụng ở chỗ hiện tại. Hãy tải bản mới về."),
        &[("Mở trang tải về", Some("open_releases"))],
    ),
];

#[test]
fn each_update_state_says_where_it_is_and_offers_what_to_do() {
    let mut window = Window::open(Tab::System);
    let mut check_places = Vec::new();
    for (name, told, buttons) in UPDATE_CASES {
        window.hear(json!({"state": name, "version": "0.2.0"}));
        let names = window.names();
        assert!(names.contains(&"PhinKey 0.1.0".to_owned()), "{name}");
        if let Some(told) = told {
            assert!(names.contains(&(*told).to_owned()), "{name}: {names:?}");
        }
        for (button, command) in *buttons {
            let key = format!("button-{button}");
            assert_eq!(window.is_disabled(&key), command.is_none(), "{name}");
            window.click(&key);
            let sent: Vec<String> = command.iter().map(|sent| (*sent).to_owned()).collect();
            assert_eq!(agent::fake::commands(), sent, "{name}: {button}");
        }
        check_places.push(window.0.find("check_updates").expect("check_updates"));
    }
    assert!(
        check_places.windows(2).all(|pair| pair[0] == pair[1]),
        "{check_places:?}"
    );
}

#[test]
fn an_update_that_cannot_be_read_is_a_problem() {
    for bad in [
        json!({"state": "ready"}),
        json!({"state": "soon"}),
        json!(1),
    ] {
        assert!(Update::read(&bad).is_err(), "{bad}");
    }
}

#[test]
fn a_restart_into_a_newer_version_is_told() {
    let mut state = State::sample();
    state.tell_updated();
    let message = state.message.expect("a message");
    assert_eq!(message.text, "Đã cập nhật lên 0.1.0.");
    assert!(!message.is_problem);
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

#[test]
fn windows_disables_animations_across_tabs_and_controls() {
    let mut state = State::sample();
    state.platform = Platform::Windows;
    let mut window = Window(Runtime::new(
        state,
        page::view,
        (page::WIDTH, 900.0),
        Env::new(false, 1.0),
    ));
    window.0.set_system_reduced_motion(false);
    window.step_still("initial mount");
    assert!(
        window.0.reduced_motion(),
        "Windows view must enable Rune reduced_motion (disabling caret blink and scroll glide)"
    );

    // Tab switches: Typing -> Macros -> Apps -> System -> Typing.
    for tab in ["Gõ tắt", "Ứng dụng", "Hệ thống", "Gõ"] {
        window.click_still(tab);
    }

    // Hover and toggle Checkbox, press shortcut field, focus text_input.
    window.hover_still("free_marking");
    window.click_still("free_marking");
    window.click_still("switch_hotkey");
    window.press_still(Key::Escape, "cancel shortcut recording");
    window.click_still("sample");
    window.write_still("a", "typing in sample text_input");

    // Popup press down/up + resolve, and button hover/press.
    window.click_still("Ứng dụng");
    window.click_still("per_app_memory");
    window.click_still("popup-Ngôn ngữ của com.googlecode.iterm2");
    window
        .0
        .resolve_popup(Some("vietnamese"))
        .expect("an open menu");
    window.step_still("resolve popup");

    window.click_still("Hệ thống");
    window.hover_still("button-Tuỳ chỉnh…");
    window.click_still("button-Tuỳ chỉnh…");
    window.click_still("button-Xong");
}

#[test]
fn windows_disables_animations_for_macros() {
    let mut window = Window::open_for(Tab::Macros, Platform::Windows);
    // Test editor mount/unmount with 4 macros (no offscreen virtual rows).
    window.click_that_moves_content("vn/edit");
    window.click_that_moves_content("button-Huỷ");

    window.fill_lists();
    window.hover_still("button-Thêm");
    window.hover_still("m00");
    window.click_still("macro-search");
    window.step_still("focus macro-search");

    // Add, cancel, re-add, save, and delete a macro (GrowthSpec + virtual_rows + editor mount/unmount).
    window.click_that_moves_content("button-Thêm");
    window.click_that_moves_content("button-Huỷ");
    window.click_that_moves_content("button-Thêm");
    window.write_still("zz", "typing macro key");
    window.click_that_moves_content("macro-text");
    window.write_still("Zebra", "typing macro text");
    window.press_still(Key::Enter, "save macro");
    window.click_that_moves_content("m00/remove");
    window.click_that_moves_content("Xoá");
}

#[test]
fn windows_scrolls_the_macro_list_at_once() {
    let mut window = Window::open_for(Tab::Macros, Platform::Windows);
    window.fill_lists();
    // Wheel scroll in macro-list must land in full on frame 1 (no multi-frame wheel glide).
    let (mx, my) = window.0.find("macro-list").expect("macro-list");
    let before_y = window.0.find("m02").expect("m02").1;
    window
        .0
        .wheel_event(WheelEvent::new(0.0, -40.0).at(mx, my).notch(true));
    window.0.frame(0.016);
    let after_first_y = window.0.find("m02").expect("m02").1;
    assert!(
        after_first_y < before_y,
        "macro-list notch wheel must land on the first frame"
    );
    // One follow-up frame hydrates newly visible virtual_rows; scroll offset must not continue gliding.
    window.step_still("macro-list after overscan hydration");
    assert_eq!(
        window.0.find("m02").expect("m02").1,
        after_first_y,
        "macro-list notch wheel must not keep gliding across frames on Windows"
    );
}

#[test]
fn windows_scrolls_the_app_list_at_once() {
    let mut window = Window::open_for(Tab::Apps, Platform::Windows);
    window.fill_lists();
    let (ax, ay) = window.0.find("app-list").expect("app-list");
    let app_before_y = window.0.find("app02.exe").expect("app02.exe").1;
    window.0.pointer_move(ax, ay);
    window.step_still("hover app-list");
    window
        .0
        .wheel_event(WheelEvent::new(0.0, -40.0).at(ax, ay).notch(true));
    window.step_still("notch wheel on app-list");
    let app_first_y = window.0.find("app02.exe").expect("app02.exe").1;
    assert!(
        app_first_y < app_before_y,
        "app-list notch wheel must land on the first frame"
    );
    window.step_still("app-list stays landed");
    assert_eq!(
        window.0.find("app02.exe").expect("app02.exe").1,
        app_first_y,
        "app-list notch wheel must not keep gliding across frames on Windows"
    );
    window.0.wheel(ax, ay, -40.0);
    window.step_still("wheel on app-list");
}

#[test]
fn mac_still_animates_on_interactive_changes() {
    let mut window = Window::open_for(Tab::Typing, Platform::Mac);
    assert!(
        !window.0.reduced_motion(),
        "macOS view must not force Rune reduced_motion"
    );
    let (x, y) = window.0.find("free_marking").expect("free_marking");
    window.0.pointer_down(x, y);
    window.0.pointer_up(x, y);
    window.0.frame(0.016);
    assert!(
        window.0.animating(),
        "macOS should still animate control transitions"
    );
}
