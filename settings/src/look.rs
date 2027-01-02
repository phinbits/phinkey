//! Colours, text sizes and spacing. Every part of the page takes them from here.
//!
//! White groups on a grey page, as in the settings of both systems. Text has a contrast of at least
//! 4.5:1 with what is behind it, and the edge of a control 3:1; a test checks both.

use rune::{Anim, Color, Spring, TextStyle};
use rune_kit_core::{CheckboxColors, Kit};

use crate::platform::Platform;

/// Between a heading and its group, and between things in a row.
pub const NEAR: f32 = 8.0;
/// Inside a group, from its edge to its text.
pub const INSET: f32 = 12.0;
/// Between groups, and around the page.
pub const APART: f32 = 16.0;
pub const ROW: f32 = 28.0;
/// For rows that hold a control taller than a box to tick.
pub const TALL_ROW: f32 = 36.0;
pub const CORNER: f32 = 8.0;

pub struct Look {
    pub dark: bool,
    pub kit: Kit,
    pub page: Color,
    pub group: Color,
    pub line: Color,
    pub text: Color,
    pub quiet: Color,
    pub accent: Color,
    pub control_edge: Color,
    /// The accent, when it is the colour of a text.
    pub link: Color,
}

impl Look {
    pub fn new(dark: bool, platform: Platform) -> Look {
        let [page, group, line, text, quiet, accent, control_edge] = if dark {
            [
                0x1C1C1F, 0x29292D, 0x3A3A40, 0xF2F2F4, 0xB0B0B8, 0x2A71E3, 0x86868F,
            ]
        } else {
            [
                0xF1F1F4, 0xFFFFFF, 0xE2E2E7, 0x1C1C1F, 0x5C5C66, 0x0A64D6, 0x85858F,
            ]
        }
        .map(Color::srgb);
        let mut kit = Kit::neutral(dark);
        kit.c.page = page;
        kit.c.layer_01 = group;
        kit.c.text_base = text;
        kit.c.text_muted = quiet;
        kit.c.border_focus = accent;
        kit.ty.text_small = body();
        kit.ty.ui = body();
        kit.metrics.checkbox = Some(CheckboxColors {
            fill: accent,
            border: accent,
            mark: Color::WHITE,
            size: 14.0,
            unchecked_border: Some(control_edge),
            ..CheckboxColors::kit(&kit)
        });
        if platform == Platform::Windows {
            kit.motion.control = Spring::NONE;
            kit.motion.overlay = Spring::NONE;
            kit.motion.disclosure = Spring::NONE;
            kit.motion = kit
                .motion
                .hover_motion(Anim::INSTANT, Anim::INSTANT)
                .press_motion(Anim::INSTANT, Anim::INSTANT);
        }
        Look {
            dark,
            link: Color::srgb(if dark { 0x7FB0FF } else { 0x0A64D6 }),
            kit,
            page,
            group,
            line,
            text,
            quiet,
            accent,
            control_edge,
        }
    }
}

/// "#RRGGBB", as the settings hold it.
pub fn paint(colour: &str) -> Option<Color> {
    let digits = colour
        .strip_prefix('#')
        .filter(|digits| digits.len() == 6)?;
    u32::from_str_radix(digits, 16).ok().map(Color::srgb)
}

pub fn body() -> TextStyle {
    TextStyle::new(13.0, 400.0).lh(18.0)
}

pub fn heading() -> TextStyle {
    TextStyle::new(13.0, 600.0).lh(18.0)
}

pub fn caption() -> TextStyle {
    TextStyle::new(11.0, 400.0).lh(14.0)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn contrast(a: Color, b: Color) -> f32 {
        let (a, b) = (a.luminance(), b.luminance());
        (a.max(b) + 0.05) / (a.min(b) + 0.05)
    }

    #[test]
    fn everything_can_be_read() {
        for dark in [false, true] {
            let look = Look::new(dark, Platform::Mac);
            for (text, on) in [
                (look.text, look.group),
                (look.text, look.page),
                (look.quiet, look.group),
                (look.quiet, look.page),
                (look.link, look.group),
                (Color::WHITE, look.accent),
            ] {
                assert!(
                    contrast(text, on) >= 4.5,
                    "dark: {dark}, {}",
                    contrast(text, on)
                );
            }
            for (edge, on) in [(look.control_edge, look.group), (look.accent, look.group)] {
                assert!(
                    contrast(edge, on) >= 3.0,
                    "dark: {dark}, {}",
                    contrast(edge, on)
                );
            }
        }
    }
}
