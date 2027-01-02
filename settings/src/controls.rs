//! The controls that change a setting. They look and work the same on every tab.

use rune::{Color, El, PopupMenu, TextEdit, Tx, row, spacer, text, text_input};

use crate::look::{Look, NEAR, body, caption};
use crate::state::State;

pub const CONTROL: f32 = 24.0;
pub const CONTROL_CORNER: f32 = 6.0;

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
            .grow(1.0)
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

/// Adds hover and press colours, applying the kit's press motion when set.
pub fn pressable(el: El, look: &Look) -> El {
    let el = el.hover(look.kit.c.hover).press(look.kit.c.pressed);
    match look.kit.motion.press {
        Some((down, up)) => el.press_motion(down, up),
        None => el,
    }
}

/// Shows its value and opens the system's own menu to pick another.
pub fn popup(
    label: &str,
    options: Vec<(String, String)>,
    chosen: &str,
    look: &Look,
    choose: impl Fn(&mut State, &str) + Clone + 'static,
) -> El {
    let value = options.iter().find(|(id, _)| id == chosen);
    let value = value.map(|(_, name)| name.clone()).unwrap_or_default();
    let key = format!("popup-{label}");
    let (anchor, chosen) = (key.clone(), chosen.to_owned());
    let open = move |_: &mut State, tx: &mut Tx| {
        let choose = choose.clone();
        let menu = PopupMenu::picker(options.clone(), &chosen);
        tx.popup_menu(menu, anchor.clone(), move |state: &mut State, picked, _| {
            if let Some(picked) = picked {
                choose(state, picked);
            }
        });
    };
    pressable(
        row()
            .key(key)
            .role("button")
            .label(format!("{label}: {value}"))
            .focusable(true)
            .h(CONTROL)
            .px(NEAR)
            .gap(NEAR)
            .center_y()
            .radius(CONTROL_CORNER)
            .border(1.0, look.control_edge)
            .on_press(open)
            .child(text(value).font(body()).color(look.text).a11y_hidden())
            .child(spacer())
            .child(text("▾").font(caption()).color(look.quiet).a11y_hidden()),
        look,
    )
}

/// The one thing to do next is filled; every other button is not.
pub fn button(name: &str, is_main: bool, look: &Look) -> El {
    let (fill, edge, ink) = if is_main {
        (look.accent, look.accent, Color::WHITE)
    } else {
        (look.group, look.control_edge, look.text)
    };
    let button = row()
        .key(format!("button-{name}"))
        .role("button")
        .label(name.to_owned())
        .focusable(true)
        .h(CONTROL)
        .px(10.0)
        .center()
        .radius(CONTROL_CORNER)
        .fill(fill)
        .border(1.0, edge)
        .child(text(name.to_owned()).font(body()).color(ink).a11y_hidden());
    if is_main {
        return button;
    }
    pressable(button, look)
}

/// Only a sign, for what repeats in every row. Its name is read aloud and shown as help.
pub fn small_button(sign: &'static str, name: &str, look: &Look) -> El {
    pressable(
        row()
            .role("button")
            .label(name.to_owned())
            .help(name.to_owned())
            .focusable(true)
            .size(CONTROL, CONTROL)
            .center()
            .radius(CONTROL_CORNER)
            .child(text(sign).font(caption()).color(look.quiet).a11y_hidden()),
        look,
    )
}

/// A field of one line. The caller says where its text is kept.
pub fn text_field(edit: &TextEdit, label: &str, hint: &str, look: &Look) -> El {
    text_input(edit, body())
        .label(label.to_owned())
        .placeholder(hint.to_owned(), look.quiet)
        .color(look.text)
        .single_line()
        .w_full()
        .h(CONTROL)
        .px(NEAR)
        .py(3.0)
        .radius(CONTROL_CORNER)
        .fill(look.group)
        .border(1.0, look.control_edge)
}
