//! The menu sign drawn as a keyboard key with a letter on it. Both shells draw it from here: the
//! outline, the colours and the two letters, each drawn for its size on whole pixels.

use std::ffi::{c_char, c_float};

/// The values of an icon's `background` that make it a key.
pub const RED: &str = "key-red";
pub const BLUE: &str = "key-blue";

/// The outline of the key in a box 824 wide: where it starts, then three points for each curve.
/// The straight sides are curves too.
const TILE: [(f32, f32); 49] = [
    (540.6, 0.0),
    (622.2, 0.0),
    (668.8, 0.0),
    (706.9, 13.9),
    (754.9, 31.4),
    (792.6, 69.1),
    (810.1, 117.1),
    (824.0, 155.2),
    (824.0, 201.8),
    (824.0, 283.4),
    (824.0, 283.4),
    (824.0, 540.6),
    (824.0, 540.6),
    (824.0, 622.2),
    (824.0, 668.8),
    (810.1, 706.9),
    (792.6, 754.9),
    (754.9, 792.6),
    (706.9, 810.1),
    (668.8, 824.0),
    (622.2, 824.0),
    (540.6, 824.0),
    (540.6, 824.0),
    (283.4, 824.0),
    (283.4, 824.0),
    (201.8, 824.0),
    (155.2, 824.0),
    (117.1, 810.1),
    (69.1, 792.6),
    (31.4, 754.9),
    (13.9, 706.9),
    (0.0, 668.8),
    (0.0, 622.2),
    (0.0, 540.6),
    (0.0, 540.6),
    (0.0, 283.4),
    (0.0, 283.4),
    (0.0, 201.8),
    (0.0, 155.2),
    (13.9, 117.1),
    (31.4, 69.1),
    (69.1, 31.4),
    (117.1, 13.9),
    (155.2, 0.0),
    (201.8, 0.0),
    (283.4, 0.0),
    (283.4, 0.0),
    (540.6, 0.0),
    (540.6, 0.0),
];

/// One drawing of the two letters, and the height of the key's side under its face.
struct Size {
    pixels: f32,
    lip: f32,
    v: [(f32, f32); 7],
    e: [(f32, f32); 12],
}

const fn e(left: f32, stem: f32, middle: f32, right: f32, rows: [f32; 6]) -> [(f32, f32); 12] {
    let [top, upper, waist, lower, foot, bottom] = rows;
    [
        (left, top),
        (right, top),
        (right, upper),
        (stem, upper),
        (stem, waist),
        (middle, waist),
        (middle, lower),
        (stem, lower),
        (stem, foot),
        (right, foot),
        (right, bottom),
        (left, bottom),
    ]
}

/// The last one is scaled for every size that has no drawing of its own.
const SIZES: [Size; 4] = [
    Size {
        pixels: 16.0,
        lip: 2.0,
        v: [
            (3.5, 3.0),
            (6.5, 3.0),
            (8.827, 7.712),
            (10.8, 3.0),
            (12.5, 3.0),
            (9.15, 11.0),
            (7.45, 11.0),
        ],
        e: e(5.0, 7.5, 10.5, 11.0, [3.0, 5.0, 6.0, 8.0, 9.0, 11.0]),
    },
    Size {
        pixels: 20.0,
        lip: 3.0,
        v: [
            (4.0, 3.0),
            (8.0, 3.0),
            (11.129, 9.556),
            (13.9, 3.0),
            (16.0, 3.0),
            (11.35, 14.0),
            (9.25, 14.0),
        ],
        e: e(6.0, 9.0, 13.0, 14.0, [3.0, 6.0, 7.0, 10.0, 11.0, 14.0]),
    },
    Size {
        pixels: 24.0,
        lip: 3.0,
        v: [
            (5.0, 4.0),
            (9.6, 4.0),
            (13.29, 11.8),
            (16.5, 4.0),
            (19.0, 4.0),
            (13.65, 17.0),
            (11.15, 17.0),
        ],
        e: e(7.0, 11.0, 16.0, 17.0, [4.0, 7.0, 9.0, 12.0, 14.0, 17.0]),
    },
    Size {
        pixels: 32.0,
        lip: 4.0,
        v: [
            (6.0, 5.0),
            (12.4, 5.0),
            (17.869, 16.06),
            (22.6, 5.0),
            (26.0, 5.0),
            (18.3, 23.0),
            (14.9, 23.0),
        ],
        e: e(9.0, 14.0, 22.0, 23.0, [5.0, 9.0, 12.0, 16.0, 19.0, 23.0]),
    },
];

/// Keep in step with `vkey.h`. Points are x and y in turn, from the top left of a square box.
#[repr(C)]
pub struct KeySign {
    pub tile: [c_float; 98],
    pub letter: [c_float; 24],
    /// 0 when the letter has no drawing, and the shell writes it in its own font.
    pub letter_points: u32,
    pub lip: c_float,
    /// Colours as 0xRRGGBB. The face goes from top to bottom.
    pub face_top: u32,
    pub face_bottom: u32,
    pub side: u32,
    pub edge: u32,
    pub ink: u32,
}

/// The key for a box `size` pixels wide and high, or nothing when `background` is no key.
pub fn key_sign(background: &str, size: f32, letter: &str) -> Option<KeySign> {
    let [face_bottom, side, edge, ink] = match background {
        RED => [0xF7EEDF, 0xCDB48F, 0xB9966C, 0xCB2B28],
        BLUE => [0xE6EEF9, 0x9DB4D3, 0x6E8DB8, 0x1F5FBF],
        _ => return None,
    };
    let drawn = SIZES
        .iter()
        .find(|each| each.pixels == size)
        .unwrap_or(&SIZES[3]);
    let scale = size / drawn.pixels;
    let points: &[(f32, f32)] = match letter {
        "V" => &drawn.v,
        "E" => &drawn.e,
        _ => &[],
    };
    let mut sign = KeySign {
        tile: [0.0; 98],
        letter: [0.0; 24],
        letter_points: points.len() as u32,
        lip: drawn.lip * scale,
        face_top: 0xFFFFFF,
        face_bottom,
        side,
        edge,
        ink,
    };
    for (to, (x, y)) in sign.tile.chunks_exact_mut(2).zip(TILE) {
        to.copy_from_slice(&[x * size / 824.0, y * size / 824.0]);
    }
    for (to, &(x, y)) in sign.letter.chunks_exact_mut(2).zip(points) {
        to.copy_from_slice(&[x * scale, y * scale]);
    }
    Some(sign)
}

/// Fills `out` and returns true when `background` makes the icon a key.
///
/// # Safety
/// `background` and `letter` must be null or UTF-8 strings, and `out` writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_key_sign_of(
    background: *const c_char,
    size: c_float,
    letter: *const c_char,
    out: *mut KeySign,
) -> bool {
    let text = |from: *const c_char| {
        let read = || unsafe { std::ffi::CStr::from_ptr(from) }.to_str().ok();
        (!from.is_null()).then(read).flatten().unwrap_or_default()
    };
    let sign = key_sign(text(background), size, text(letter));
    let is_key = sign.is_some();
    if let Some(sign) = sign {
        unsafe { out.write(sign) };
    }
    is_key
}

#[cfg(test)]
mod tests {
    use super::*;

    fn bounds(points: &[f32]) -> [f32; 4] {
        points
            .chunks_exact(2)
            .fold([f32::MAX, f32::MAX, 0.0, 0.0], |b, p| {
                [
                    b[0].min(p[0]),
                    b[1].min(p[1]),
                    b[2].max(p[0]),
                    b[3].max(p[1]),
                ]
            })
    }

    #[test]
    fn each_letter_is_centred_on_the_face_at_every_size() {
        for size in [16.0, 20.0, 24.0, 32.0, 40.0] {
            for (background, letter) in [(RED, "V"), (BLUE, "E")] {
                let sign = key_sign(background, size, letter).unwrap();
                let drawn = &sign.letter[..sign.letter_points as usize * 2];
                let [left, top, right, bottom] = bounds(drawn);
                // The drawing puts the V's box within a twentieth of a pixel of the middle.
                assert!(
                    ((left + right) / 2.0 - size / 2.0).abs() <= 0.051,
                    "{letter} {size}"
                );
                assert!(((top + bottom) / 2.0 - (size - sign.lip) / 2.0).abs() < 0.001);
                let [left, top, right, bottom] = bounds(&sign.tile);
                assert!(left == 0.0 && top == 0.0);
                assert!((right - size).abs() < 0.001 && (bottom - size).abs() < 0.001);
            }
        }
    }

    #[test]
    fn only_a_key_is_one_and_other_text_has_no_drawing() {
        for background in ["", "auto", "#D32F2F", "key-green"] {
            assert!(key_sign(background, 16.0, "V").is_none());
        }
        assert_eq!(key_sign(RED, 16.0, "VN").unwrap().letter_points, 0);
        assert_eq!(key_sign(RED, 16.0, "E").unwrap().letter_points, 12);
    }
}
