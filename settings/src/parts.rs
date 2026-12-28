//! The parts the page is built from, so that the same kind of setting looks the same everywhere.

use rune::{Color, El, col, el, row, spacer, text};
use rune_kit_core::Checkbox;

use crate::look::{APART, CORNER, INSET, Look, NEAR, ROW, TALL_ROW, body, heading};
use crate::state::{State, Tab};

pub const FIELD: f32 = 112.0;
pub const CONTROL: f32 = 24.0;
pub const CONTROL_CORNER: f32 = 6.0;
/// How far an option moves in under the one it needs.
const INDENT: f32 = 20.0;

/// A title and the group below it.
pub fn section(title: &str, group: El, look: &Look) -> El {
    let title = text(title.to_owned()).font(heading()).color(look.text);
    // In line with the text inside the group.
    let title = row().pl(INSET).child(title);
    col().w_full().gap(4.0).child(title).child(group)
}

/// Two halves of the same width, side by side.
pub fn columns(left: El, right: El) -> El {
    let half = |side: El| col().grow(1.0).flex_basis(0.0).child(side);
    row()
        .w_full()
        .gap(APART)
        .child(half(left))
        .child(half(right))
}

/// Rows on a surface of their own, with a line between them that starts where their text does.
pub fn group(rows: impl IntoIterator<Item = El>, look: &Look) -> El {
    let mut group = col()
        .w_full()
        .radius(CORNER)
        .fill(look.group)
        .border(1.0, look.line);
    for (i, row) in rows.into_iter().enumerate() {
        if i > 0 {
            let line = el().w_full().h(1.0).fill(look.line);
            group = group.child(col().w_full().pl(INSET).child(line));
        }
        group = group.child(row);
    }
    group
}

/// A name on the left and its control on the right.
pub fn control_row(name: &str, help: &str, control: El, look: &Look) -> El {
    let name = text(name.to_owned()).font(body()).color(look.text);
    let name = row()
        .key(format!("name-{help}"))
        .child(name)
        .help(help.to_owned());
    row()
        .w_full()
        .h(TALL_ROW)
        .px(INSET)
        .gap(NEAR)
        .center_y()
        .child(name)
        .child(spacer())
        .child(control)
}

/// A name above its control.
pub fn stacked(name: &str, help: &str, control: El, look: &Look) -> El {
    let name_text = text(name.to_owned()).font(body()).color(look.quiet);
    let name_text = row()
        .key(format!("name-{name}"))
        .child(name_text)
        .help(help.to_owned());
    col().gap(4.0).child(name_text).child(control)
}

/// Parts of their own width in one row, the first and last at its ends.
pub fn spread(parts: [El; 3]) -> El {
    let [first, middle, last] = parts;
    row()
        .w_full()
        .padding(INSET)
        .child(first)
        .child(spacer())
        .child(middle)
        .child(spacer())
        .child(last)
}

pub struct Check {
    setting: &'static str,
    title: &'static str,
    help: String,
    enabled: bool,
    depth: f32,
}

impl Check {
    pub fn new(setting: &'static str, title: &'static str) -> Check {
        Check {
            setting,
            title,
            help: String::new(),
            enabled: true,
            depth: 0.0,
        }
    }

    pub fn help(self, help: impl Into<String>) -> Check {
        Check {
            help: help.into(),
            ..self
        }
    }

    /// Sits under an option and is dimmed while that is off.
    pub fn under(self, depth: u8, enabled: bool) -> Check {
        Check {
            depth: f32::from(depth) * INDENT,
            enabled,
            ..self
        }
    }

    pub fn build(self, state: &State, look: &Look) -> El {
        let setting = self.setting;
        let check = Checkbox::new(state.is_on(setting))
            .label(self.title)
            .gap(NEAR)
            .disabled(!self.enabled)
            .on_toggle(move |state: &mut State| state.toggle(setting))
            .build(&look.kit)
            .key(setting)
            .help(self.help)
            // The whole row can be clicked.
            .w_full()
            .h(ROW);
        row()
            .w_full()
            .h(ROW)
            .pl(INSET + self.depth)
            .pr(INSET)
            .center_y()
            .opacity(if self.enabled { 1.0 } else { 0.5 })
            .child(check)
    }
}

/// The parts of the window. The one shown stands on a surface.
pub fn tabs(shown: Tab, look: &Look) -> El {
    let mut tabs = row().role("tablist").label("Các mục cài đặt").gap(4.0);
    for (tab, name) in [(Tab::Typing, "Gõ"), (Tab::System, "Hệ thống")] {
        let is_shown = tab == shown;
        let (fill, line, ink) = if is_shown {
            (look.group, look.line, look.text)
        } else {
            (Color::TRANSPARENT, Color::TRANSPARENT, look.quiet)
        };
        let button = row()
            .key(name)
            .role("tab")
            .label(name)
            .a11y_selected(is_shown)
            .focusable(true)
            .h(CONTROL)
            .px(INSET)
            .center()
            .radius(CONTROL_CORNER)
            .fill(fill)
            .border(1.0, line)
            .on_press(move |state: &mut State| state.show(tab))
            .child(text(name).font(heading()).color(ink).a11y_hidden());
        tabs = tabs.child(button);
    }
    row().w_full().center().child(tabs)
}

/// One of a few values, side by side. The one in use is filled.
pub fn segments(
    label: &str,
    options: &'static [(&'static str, &'static str)],
    chosen: &str,
    look: &Look,
    choose: impl Fn(&mut State, &'static str) + Clone + 'static,
) -> El {
    let mut segments = row()
        .role("radiogroup")
        .label(label.to_owned())
        .h(CONTROL)
        .radius(CONTROL_CORNER)
        .border(1.0, look.control_edge)
        .padding(2.0);
    for (name, value) in options {
        let is_chosen = *value == chosen;
        let (fill, ink) = if is_chosen {
            (look.accent, Color::WHITE)
        } else {
            (Color::TRANSPARENT, look.text)
        };
        let choose = choose.clone();
        let segment = row()
            .key(*value)
            .role("radio")
            .label(*name)
            .checked(is_chosen)
            .focusable(true)
            .h(CONTROL - 4.0)
            .min_w(FIELD / 2.0 - 2.0)
            .px(NEAR)
            .center()
            .radius(CONTROL_CORNER - 2.0)
            .fill(fill)
            .on_press(move |state: &mut State| choose(state, value))
            .child(text(*name).font(body()).color(ink).a11y_hidden());
        segments = segments.child(segment);
    }
    segments
}
