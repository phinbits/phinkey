//! The fields that show a shortcut and record a new one.

use rune::{El, row, text};
use serde_json::Value;

use crate::look::{Look, NEAR, body, caption};
use crate::parts::{CONTROL, CONTROL_CORNER, FIELD};
use crate::shortcut;
use crate::state::State;

pub struct ShortcutField {
    pub setting: &'static str,
    /// For those who can't see the text above it.
    pub name: &'static str,
    /// Otherwise Escape alone cancels.
    pub allows_escape: bool,
}

impl ShortcutField {
    /// Click, then press the new shortcut.
    pub fn build(self, state: &State, look: &Look) -> El {
        let ShortcutField {
            setting,
            name,
            allows_escape,
        } = self;
        let shortcut = state.text(setting);
        let is_on = state.recorder.is_on(setting);
        let (label, ink) = match shortcut {
            _ if is_on => ("Nhấn phím…".to_owned(), look.text),
            "" => ("Đặt phím tắt".to_owned(), look.quiet),
            _ => (shortcut::label(shortcut, state.platform), look.text),
        };
        let record = row()
            .key(setting)
            .role("button")
            .label(format!("{name}: {label}"))
            .focusable(true)
            .grow(1.0)
            .h(CONTROL)
            .pl(NEAR)
            .center_y()
            .radius(CONTROL_CORNER)
            .hover(look.kit.c.hover)
            .press(look.kit.c.pressed)
            .on_press(move |state: &mut State| state.toggle_recording(setting, allows_escape))
            .child(text(label).font(body()).color(ink).a11y_hidden());
        let clear = small_button("✕", "Bỏ phím tắt", look)
            .key(format!("{setting}-clear"))
            .on_press(move |state: &mut State| state.set(setting, Value::from("")));
        let can_clear = !shortcut.is_empty() && !is_on;
        let (width, edge) = if is_on {
            (2.0, look.accent)
        } else {
            (1.0, look.control_edge)
        };
        row()
            .w(FIELD)
            .h(CONTROL)
            .center_y()
            .radius(CONTROL_CORNER)
            .border(width, edge)
            .child(record)
            .children(can_clear.then_some(clear))
    }
}

/// The main shortcut, and a second one for those who add it.
pub fn switch_shortcuts(state: &State, look: &Look) -> El {
    const SECOND: &str = "switch_hotkey_2";
    let field = |setting, name| {
        ShortcutField {
            setting,
            name,
            allows_escape: false,
        }
        .build(state, look)
    };
    let has_second = !state.text(SECOND).is_empty() || state.recorder.is_on(SECOND);
    let second = if has_second {
        field(SECOND, "Phím chuyển thứ hai")
    } else {
        small_button("+", "Thêm phím chuyển thứ hai", look)
            .key("add-shortcut")
            .border(1.0, look.control_edge)
            .on_press(|state: &mut State| state.toggle_recording(SECOND, false))
    };
    // As wide without the second one, so that nothing moves when it is added.
    row()
        .w(FIELD * 2.0 + NEAR)
        .gap(NEAR)
        .child(field("switch_hotkey", "Chuyển Việt – Anh"))
        .child(second)
}

fn small_button(sign: &'static str, name: &'static str, look: &Look) -> El {
    row()
        .role("button")
        .label(name)
        .help(name)
        .focusable(true)
        .size(CONTROL, CONTROL)
        .center()
        .radius(CONTROL_CORNER)
        .hover(look.kit.c.hover)
        .press(look.kit.c.pressed)
        .child(text(sign).font(caption()).color(look.quiet).a11y_hidden())
}
