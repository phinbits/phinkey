//! The ready-made icons to choose from.

use rune::{Color, El, TextStyle, col, row, text};

use vkey_core::key_sign::key_sign;

use crate::icons::{Icon, Preset};
use crate::look::{CORNER, Look, NEAR, caption, paint};
use crate::platform::Platform;
use crate::state::State;

/// How large the letter in a box is drawn.
const BOXED_SIZE: f32 = 12.0;

/// One of the ready-made pairs. The one in use has a frame.
pub fn preset_tile(preset: &'static Preset, state: &State, look: &Look) -> El {
    let is_used = *state.get("icon") == preset.json();
    // Only the Mac draws a letter larger when it has no box.
    let bare_size = if state.platform == Platform::Mac {
        16.0
    } else {
        BOXED_SIZE
    };
    let icons = row()
        .gap(NEAR)
        .center_y()
        .child(icon(preset.vietnamese, bare_size, look))
        .child(icon(preset.english, bare_size, look));
    let (width, edge) = if is_used {
        (2.0, look.accent)
    } else {
        (1.0, look.line)
    };
    let frame = row()
        .w_full()
        .h(36.0)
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

fn icon(icon: Icon, bare_size: f32, look: &Look) -> El {
    let letters = |colour: Color, size: f32| {
        text(icon.value)
            .font(TextStyle::new(size, 700.0).lh(16.0))
            .color(colour)
    };
    let shape = row().h(18.0).min_w(20.0).px(4.0).center().radius(4.0);
    if let Some(key) = key_sign(icon.background, 16.0, icon.value) {
        let paint = |rgb| Color::srgb(rgb);
        let face = row()
            .w(18.0)
            .h(16.0)
            .center()
            .radius(4.0)
            .fill(paint(key.face_bottom))
            .child(letters(paint(key.ink), BOXED_SIZE));
        return col()
            .size(18.0, 18.0)
            .radius(4.0)
            .fill(paint(key.side))
            .child(face);
    }
    match icon.background {
        _ if icon.is_flag() => text(icon.value).font(TextStyle::new(18.0, 400.0).lh(20.0)),
        "" if icon.outline => shape
            .border(1.5, look.text)
            .child(letters(look.text, BOXED_SIZE)),
        "" => letters(look.text, bare_size),
        "auto" => shape.fill(look.text).child(letters(look.group, BOXED_SIZE)),
        colour => shape
            .fill(paint(colour).unwrap_or(look.text))
            .child(letters(Color::WHITE, BOXED_SIZE)),
    }
}
