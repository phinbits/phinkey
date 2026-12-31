//! Turns a picked file into the picture the settings keep: see `vkey_core::picture`. The file is
//! capped before it is read and drawn in a process of its own, whose answer is checked like any other
//! untrusted input.

use std::fs::File;
use std::io::Read;
use std::path::Path;

use image::{ImageFormat, RgbaImage};
use vkey_core::picture;

use crate::picture_child;
use crate::picture_drawing::{Source, UNREADABLE};

const LARGEST_SVG: u64 = 1 << 20;
const LARGEST_PHOTO: u64 = 20 << 20;

pub struct OwnPicture {
    /// What goes into the icon's `value`.
    pub value: String,
    /// All black or all white, as icons for a bar are drawn: it should take the bar's colour.
    pub is_one_colour: bool,
}

pub fn read(path: &Path) -> Result<OwnPicture, String> {
    let extension = path.extension().unwrap_or_default().to_ascii_lowercase();
    let (source, largest) = if extension == "svg" {
        (Source::Svg, LARGEST_SVG)
    } else {
        (Source::Photo, LARGEST_PHOTO)
    };
    checked(&picture_child::draw(source, read_capped(path, largest)?)?)
}

/// Only a PNG no larger than what the shells take is decoded.
fn checked(png: &[u8]) -> Result<OwnPicture, String> {
    let value = picture::encode(png);
    picture::png(&value).ok_or(UNREADABLE)?;
    let drawn = image::load_from_memory_with_format(png, ImageFormat::Png)
        .map_err(|_| UNREADABLE)?
        .into_rgba8();
    Ok(OwnPicture {
        value,
        is_one_colour: is_one_colour(&drawn),
    })
}

fn read_capped(path: &Path, largest: u64) -> Result<Vec<u8>, String> {
    let failed = |error: std::io::Error| format!("Không đọc được tệp: {error}");
    let mut bytes = Vec::new();
    let file = File::open(path).map_err(failed)?;
    file.take(largest + 1)
        .read_to_end(&mut bytes)
        .map_err(failed)?;
    if bytes.len() as u64 > largest {
        return Err(format!(
            "Tệp này quá lớn: tối đa {} MB cho loại ảnh này.",
            largest >> 20
        ));
    }
    Ok(bytes)
}

fn is_one_colour(drawn: &RgbaImage) -> bool {
    // Faint pixels have no colour to speak of.
    let mut seen = drawn.pixels().filter(|pixel| pixel[3] > 32);
    let all = |is: fn(&u8) -> bool| seen.clone().all(|pixel| pixel.0[..3].iter().all(is));
    let answer = all(|part| *part <= 48) || all(|part| *part >= 207);
    answer && seen.next().is_some()
}

#[cfg(test)]
#[path = "own_picture_tests.rs"]
mod tests;
