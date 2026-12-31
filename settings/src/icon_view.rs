//! The icon editor on the page: a row for each part of the icon, and how it looks on both bars.

use rune::{Color, El, Tx, el, row, spacer, text};
use serde_json::json;

use crate::controls::{CONTROL, button, segments, small_button, text_field};
use crate::icon_editor::{
    LANGUAGES, Language, Part, change, choose_kind, fill, frame, frame_background, part,
    pick_image, pick_symbol, save_typed, style, toggle,
};
use crate::icons::AUTOMATIC;
use crate::look::{CORNER, INSET, Look, NEAR, body, caption, paint};
use crate::parts::{control_row, group};
use crate::platform::Platform;
use crate::state::State;

const KINDS: &[(&str, &str)] = &[("Chữ", "text"), ("Ký hiệu", "symbol"), ("Ảnh", "image")];
const FRAMES: &[(&str, &str)] = &[
    ("Không", "none"),
    ("Viền", "outline"),
    ("Đặc", "filled"),
    ("Phím", "key"),
];
/// What comes before the colours. The values are what gets saved.
const INKS: &[(&str, &str)] = &[("Tự động", "")];
const PICTURE_INKS: &[(&str, &str)] = &[("Màu của ảnh", ""), ("Theo màu thanh", AUTOMATIC)];
const FILLS: &[(&str, &str)] = &[("Tự động", AUTOMATIC)];
const COLOURS: [(&str, &str); 8] = [
    ("Trắng", "#FFFFFF"),
    ("Đen", "#000000"),
    ("Đỏ", "#D32F2F"),
    ("Cam", "#F57C00"),
    ("Vàng", "#FBC02D"),
    ("Xanh lá", "#388E3C"),
    ("Xanh dương", "#1976D2"),
    ("Tím", "#7B1FA2"),
];

pub fn view(state: &State, look: &Look) -> El {
    let (editor, style) = (&state.icon, style(state));
    let language = segments(
        "Biểu tượng của",
        LANGUAGES,
        editor.language.name(),
        look,
        |state, name| {
            save_typed(state);
            state.icon.language = if name == "english" {
                Language::English
            } else {
                Language::Vietnamese
            };
            fill(state);
        },
    );
    let top = row()
        .w_full()
        .h(44.0)
        .px(INSET)
        .gap(NEAR)
        .center_y()
        .child(language)
        .child(spacer())
        .children(previews(state));
    let kind = segments("Hiển thị", KINDS, part(style, "kind"), look, choose_kind);
    let frames = segments("Khung", FRAMES, frame(style), look, |state, frame| {
        let background = frame_background(frame, state.icon.language);
        change(
            state,
            &[
                ("outline", json!(frame == "outline")),
                ("background", json!(background)),
            ],
        );
    });
    let ink_choices = if part(style, "kind") == "image" {
        PICTURE_INKS
    } else {
        INKS
    };
    let ink = colours(Part::Foreground, ink_choices, state, look);
    let fill = dimmed(
        colours(Part::Background, FILLS, state, look),
        frame(style) != "filled",
    );
    let rows = [
        top,
        control_row("Hiển thị", "", kind, look),
        content(state, look),
        control_row("Khung", "", frames, look),
        control_row("Màu", "", ink, look),
        control_row("Màu nền", "Cần khung Đặc.", fill, look),
    ];
    group(rows, look)
}

fn dimmed(control: El, off: bool) -> El {
    control.disabled(off).opacity(if off { 0.4 } else { 1.0 })
}

/// Both icons on a dark and on a light bar, drawn by PhinKey itself.
fn previews(state: &State) -> impl Iterator<Item = El> {
    let bars = [Color::srgb(0x1F1F1F), Color::srgb(0xEEEEEE)];
    let shown = state.icon.previews.iter().zip(bars);
    shown.map(|(icons, bar)| {
        let icons = icons.iter().map(|icon| {
            let (width, height) = icon.size();
            let scale = 18.0 / height.max(1) as f32;
            el().size(width as f32 * scale, 18.0).pixels(icon)
        });
        row()
            .h(28.0)
            .min_w(64.0)
            .px(NEAR)
            .gap(NEAR)
            .center()
            .radius(CORNER)
            .fill(bar)
            .children(icons)
    })
}

/// The letters, the name of the symbol, or the picture.
fn content(state: &State, look: &Look) -> El {
    let style = style(state);
    let is_mac = state.platform == Platform::Mac;
    let field = |hint: &str| typed(Part::Value, "Nội dung", hint, state, look);
    let (name, help, control) = match part(style, "kind") {
        "image" => {
            let is_reading = state.icon.is_reading;
            let status = if is_reading {
                "Đang đọc ảnh…"
            } else if state.icon.has_picture {
                "Đang dùng ảnh bạn chọn."
            } else {
                "Chưa có ảnh."
            };
            let status = text(status).font(body()).color(look.quiet);
            let pick = button("Chọn ảnh…", false, look)
                .on_press(|_: &mut State, tx: &mut Tx| pick_image(tx));
            let pick = dimmed(pick, is_reading);
            (
                "Ảnh",
                "PNG, SVG, JPG, GIF, BMP hoặc ICO.",
                row().gap(NEAR).center_y().child(status).child(pick),
            )
        }
        "symbol" if is_mac => {
            let pick = small_button("▾", "Ký hiệu hay dùng", look)
                .key("symbols")
                .on_press(pick_symbol);
            let field = field("sun.max.fill").w(180.0);
            (
                "Ký hiệu",
                "Dùng được mọi tên trong ứng dụng SF Symbols của Apple.",
                row().gap(4.0).child(field).child(pick),
            )
        }
        "symbol" => (
            "Ký hiệu",
            "Mã trong Segoe Fluent Icons, ví dụ E765.",
            field("E765").w(96.0),
        ),
        _ => ("Chữ", "Một đến ba chữ là dễ đọc nhất.", field("V").w(96.0)),
    };
    control_row(name, help, control, look)
}

fn typed(which: Part, label: &str, hint: &str, state: &State, look: &Look) -> El {
    let edit = match which {
        Part::Value => &state.icon.value,
        Part::Foreground => &state.icon.foreground,
        Part::Background => &state.icon.background,
    };
    text_field(edit, label, hint, look)
        .key(format!("icon-{}", which.setting()))
        .on_edit(move |state: &mut State| which.edit(&mut state.icon))
        .on_submit(|state: &mut State, _| save_typed(state))
        .on_focus_lost(|state: &mut State, _: &mut Tx| save_typed(state))
}

/// Colours to pick from, with the `first` ones ahead and any other colour last.
fn colours(which: Part, first: &'static [(&str, &str)], state: &State, look: &Look) -> El {
    let chosen = part(style(state), which.setting());
    let choices = first.iter().copied().chain(COLOURS);
    let swatches = choices.map(|(name, value)| {
        let is_chosen = chosen == value;
        let dot = el()
            .size(16.0, 16.0)
            .radius(8.0)
            .border(1.0, look.control_edge);
        let dot = match paint(value) {
            Some(colour) => dot.fill(colour),
            // Several colours: the ones the picture has.
            None if name == PICTURE_INKS[0].0 => dot.linear_gradient(
                std::f32::consts::FRAC_PI_4,
                [(0.2, Color::srgb(0xFBC02D)), (0.8, Color::srgb(0x1976D2))],
            ),
            // Half of each bar: it follows the bar.
            None => dot.linear_gradient(
                std::f32::consts::FRAC_PI_2,
                [(0.5, Color::BLACK), (0.5, Color::WHITE)],
            ),
        };
        row()
            .key(name)
            .role("radio")
            .label(name)
            .help(name)
            .checked(is_chosen)
            .focusable(true)
            .size(CONTROL - 2.0, CONTROL - 2.0)
            .center()
            .radius(CONTROL / 2.0)
            .border(
                2.0,
                if is_chosen {
                    look.accent
                } else {
                    Color::TRANSPARENT
                },
            )
            .on_press(move |state: &mut State| change(state, &[(which.setting(), json!(value))]))
            .child(dot)
    });
    let label = match which {
        Part::Background => "Mã màu nền",
        _ => "Mã màu",
    };
    let code = typed(which, label, "#C62828", state, look).w(78.0);
    row()
        .key(which.setting())
        .center_y()
        .gap(1.0)
        .children(swatches)
        .child(el().w(NEAR))
        .child(code)
}

/// A caption for the button that opens the editor.
pub fn opener(state: &State, look: &Look) -> El {
    let name = if state.icon.is_open {
        "Xong"
    } else {
        "Tuỳ chỉnh…"
    };
    let hint = text("Mỗi thay đổi hiện ngay trên thanh.")
        .font(caption())
        .color(look.quiet);
    row()
        .w_full()
        .gap(NEAR)
        .center_y()
        .children(state.icon.is_open.then_some(hint))
        .child(spacer())
        .child(button(name, false, look).on_press(toggle))
}
