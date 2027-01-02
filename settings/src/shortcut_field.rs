//! The fields that show a shortcut and record a new one.

use rune::{El, col, row, text};
use serde_json::Value;

use crate::controls::{CONTROL, CONTROL_CORNER, pressable, small_button};
use crate::look::{Look, NEAR, body};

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
        let record = pressable(
            row()
                .key(setting)
                .role("button")
                .label(format!("{name}: {label}"))
                .focusable(true)
                .grow(1.0)
                .min_w(0.0)
                .min_h(CONTROL)
                .pl(NEAR)
                .py(3.0)
                .center_y()
                .radius(CONTROL_CORNER)
                .on_press(move |state: &mut State| state.toggle_recording(setting, allows_escape))
                // A long one goes on to a second line.
                .child(
                    col()
                        .grow(1.0)
                        .min_w(0.0)
                        .flex_basis(0.0)
                        .child(text(label).font(body()).color(ink).wrap().a11y_hidden()),
                ),
            look,
        );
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
            .w_full()
            .min_h(CONTROL)
            .center_y()
            .radius(CONTROL_CORNER)
            .border(width, edge)
            .child(record)
            .children(can_clear.then_some(clear))
    }
}

/// The main shortcut, and below it a second one for those who add it.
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
    let first = field("switch_hotkey", "Chuyển Việt – Anh");
    if !state.text(SECOND).is_empty() || state.recorder.is_on(SECOND) {
        let second = field(SECOND, "Phím chuyển thứ hai");
        return col().w_full().gap(4.0).child(first).child(second);
    }
    let add = small_button("+", "Thêm phím chuyển thứ hai", look)
        .key("add-shortcut")
        .border(1.0, look.control_edge)
        .on_press(|state: &mut State| state.toggle_recording(SECOND, false));
    let first = row().grow(1.0).min_w(0.0).child(first);
    row().w_full().gap(4.0).child(first).child(add)
}
