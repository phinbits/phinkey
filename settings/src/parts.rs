//! The parts the page is built from, so that the same kind of setting looks the same everywhere.

use rune::{Color, El, TextStyle, col, el, row, spacer, text};
use rune_kit_core::Checkbox;
use serde_json::Value;

use crate::icons::{Icon, Preset};
use crate::look::{APART, CORNER, INSET, Look, NEAR, ROW, TALL_ROW, body, caption, heading};
use crate::shortcut;
use crate::state::State;

const FIELD: f32 = 128.0;
const CONTROL: f32 = 28.0;
const CONTROL_CORNER: f32 = 6.0;
/// How far an option moves in under the one it needs.
const INDENT: f32 = 24.0;

/// A title and the group below it.
pub fn section(title: &str, group: El, look: &Look) -> El {
    let title = text(title.to_owned()).font(heading()).color(look.text);
    // In line with the text inside the group.
    let title = row().pl(INSET).child(title);
    col().w_full().gap(NEAR).child(title).child(group)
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

/// Something to press, with an edge that says so.
fn button(label: String, ink: Color, look: &Look) -> El {
    row()
        .role("button")
        .label(label.clone())
        .focusable(true)
        .h(CONTROL)
        .px(INSET)
        .center()
        .radius(CONTROL_CORNER)
        .border(1.0, look.control_edge)
        .hover(look.kit.c.hover)
        .press(look.kit.c.pressed)
        .child(text(label).font(body()).color(ink).a11y_hidden())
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
            .center()
            .radius(CONTROL_CORNER - 2.0)
            .fill(fill)
            .on_press(move |state: &mut State| choose(state, value))
            .child(text(*name).font(body()).color(ink).a11y_hidden());
        segments = segments.child(segment);
    }
    segments
}

/// Click, then press the new shortcut.
pub fn shortcut_field(
    setting: &'static str,
    allows_escape: bool,
    state: &State,
    look: &Look,
) -> El {
    let shortcut = state.text(setting);
    let is_on = state.recorder.is_on(setting);
    let (label, ink) = match shortcut {
        _ if is_on => ("Nhấn phím…".to_owned(), look.text),
        "" => ("Chưa đặt".to_owned(), look.quiet),
        _ => (shortcut::label(shortcut, state.platform), look.text),
    };
    let record = button(label, ink, look)
        .key(setting)
        .min_w(FIELD)
        .on_press(move |state: &mut State| state.toggle_recording(setting, allows_escape));
    let record = if is_on {
        record.border(2.0, look.accent)
    } else {
        record
    };
    let clear = row()
        .key(format!("{setting}-clear"))
        .role("button")
        .label("Bỏ phím tắt")
        .help("Bỏ phím tắt")
        .focusable(true)
        .size(CONTROL, CONTROL)
        .center()
        .radius(CONTROL_CORNER)
        .hover(look.kit.c.hover)
        .press(look.kit.c.pressed)
        .on_press(move |state: &mut State| state.set(setting, Value::from("")))
        .child(text("✕").font(caption()).color(look.quiet).a11y_hidden());
    let can_clear = !shortcut.is_empty() && !is_on;
    row()
        .gap(4.0)
        .center_y()
        .children(can_clear.then_some(clear))
        .child(record)
}

/// One of the ready-made pairs. The one in use has a frame.
pub fn preset_tile(preset: &'static Preset, state: &State, look: &Look) -> El {
    let is_used = *state.get("icon") == preset.json();
    let icons = row()
        .gap(NEAR)
        .center_y()
        .child(icon(preset.vietnamese, look))
        .child(icon(preset.english, look));
    let (width, edge) = if is_used {
        (2.0, look.accent)
    } else {
        (1.0, look.line)
    };
    let frame = row()
        .w_full()
        .h(48.0)
        .center()
        .radius(CORNER)
        .fill(look.group)
        .border(width, edge)
        .child(icons);
    let ink = if is_used { look.text } else { look.quiet };
    let name = text(preset.name).font(caption()).color(ink).a11y_hidden();
    col()
        .key(preset.name)
        .role("radio")
        .label(preset.name)
        .checked(is_used)
        .focusable(true)
        .grow(1.0)
        .flex_basis(0.0)
        .gap(4.0)
        .on_press(|state: &mut State| state.set("icon", preset.json()))
        .child(frame)
        .child(row().w_full().center().child(name))
}

fn icon(icon: Icon, look: &Look) -> El {
    let letters = |colour: Color, size: f32| {
        text(icon.value)
            .font(TextStyle::new(size, 700.0).lh(16.0))
            .color(colour)
    };
    let shape = row().h(18.0).min_w(20.0).px(4.0).center().radius(4.0);
    match icon.background {
        _ if icon.is_flag() => text(icon.value).font(TextStyle::new(18.0, 400.0).lh(20.0)),
        "" if icon.outline => shape.border(1.5, look.text).child(letters(look.text, 12.0)),
        "" => letters(look.text, 16.0),
        "auto" => shape.fill(look.text).child(letters(look.group, 12.0)),
        colour => shape
            .fill(paint(colour).unwrap_or(look.text))
            .child(letters(Color::WHITE, 12.0)),
    }
}

/// "#RRGGBB", as the settings hold it.
fn paint(colour: &str) -> Option<Color> {
    u32::from_str_radix(colour.strip_prefix('#')?, 16)
        .ok()
        .map(Color::srgb)
}
