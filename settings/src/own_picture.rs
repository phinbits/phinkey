//! Turns a picked file into the picture the settings keep: see `vkey_core::picture`. The file is
//! untrusted: it is capped before it is read, and an SVG reaches nothing outside itself.

use std::fs::File;
use std::io::{Cursor, Read};
use std::path::Path;

use image::imageops::{self, FilterType};
use image::{DynamicImage, ImageDecoder, ImageFormat, ImageReader, Limits, RgbaImage};
use resvg::{tiny_skia, usvg};
use vkey_core::picture::{self, HEIGHT, MAX_WIDTH};

use crate::files;

const LARGEST_SVG: u64 = 1 << 20;
const LARGEST_PHOTO: u64 = 20 << 20;
/// More than a phone's largest photo.
const MOST_PIXELS: u64 = 64_000_000;
const MOST_MEMORY: u64 = 256 << 20;
const DRAWING_STACK: usize = 32 << 20;

const UNREADABLE: &str = "Không đọc được ảnh này. Hãy chọn tệp PNG, JPG, GIF, BMP, ICO hoặc SVG.";
const TOO_WIDE: &str = "Ảnh này quá dài: chiều ngang tối đa gấp 4 lần chiều cao.";
const TOO_MANY_PIXELS: &str = "Ảnh này quá lớn. Hãy thu nhỏ nó rồi chọn lại.";

pub struct OwnPicture {
    /// What goes into the icon's `value`.
    pub value: String,
    /// All black or all white, as icons for a bar are drawn: it should take the bar's colour.
    pub is_one_colour: bool,
}

pub fn read(path: &Path) -> Result<OwnPicture, String> {
    // Drawing goes as deep as the file is nested, which a window's own stack may not.
    std::thread::scope(|scope| {
        let thread = std::thread::Builder::new().stack_size(DRAWING_STACK);
        let reading = thread.spawn_scoped(scope, || convert(path));
        let reading = reading.map_err(|error| format!("Chưa đọc được ảnh: {error}"))?;
        reading.join().unwrap_or_else(|_| Err(UNREADABLE.into()))
    })
}

fn convert(path: &Path) -> Result<OwnPicture, String> {
    let extension = path.extension().unwrap_or_default().to_ascii_lowercase();
    let drawn = if extension == "svg" {
        draw_svg(&read_capped(path, LARGEST_SVG)?)?
    } else {
        draw_photo(&read_capped(path, LARGEST_PHOTO)?)?
    };
    if drawn.pixels().all(|pixel| pixel[3] == 0) {
        return Err("Ảnh này trống, không có gì để hiện.".into());
    }
    let mut png = Cursor::new(Vec::new());
    drawn
        .write_to(&mut png, ImageFormat::Png)
        .map_err(|error| format!("Chưa đổi được ảnh: {error}"))?;
    Ok(OwnPicture {
        value: picture::encode(png.get_ref()),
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

/// The width that goes with our height.
fn width_for(width: f32, height: f32) -> Result<u32, String> {
    if width > 4.0 * height {
        return Err(TOO_WIDE.into());
    }
    Ok(((width * HEIGHT as f32 / height).round() as u32).clamp(1, MAX_WIDTH))
}

fn draw_photo(bytes: &[u8]) -> Result<RgbaImage, String> {
    let unreadable = |_| UNREADABLE.to_owned();
    let mut reader = ImageReader::new(Cursor::new(bytes))
        .with_guessed_format()
        .map_err(|_| UNREADABLE)?;
    let mut limits = Limits::default();
    limits.max_alloc = Some(MOST_MEMORY);
    reader.limits(limits);
    let mut decoder = reader.into_decoder().map_err(unreadable)?;
    let (width, height) = decoder.dimensions();
    if u64::from(width) * u64::from(height) > MOST_PIXELS || decoder.total_bytes() > MOST_MEMORY {
        return Err(TOO_MANY_PIXELS.into());
    }
    let orientation = decoder.orientation().map_err(unreadable)?;
    let mut photo = DynamicImage::from_decoder(decoder).map_err(unreadable)?;
    photo.apply_orientation(orientation);
    let width = width_for(photo.width() as f32, photo.height() as f32)?;
    Ok(resized(photo.into_rgba8(), width))
}

/// With the colours weighted by how opaque they are, so that unseen ones don't darken the edges.
fn resized(mut photo: RgbaImage, width: u32) -> RgbaImage {
    for pixel in photo.pixels_mut() {
        let alpha = u32::from(pixel[3]);
        for part in &mut pixel.0[..3] {
            *part = ((u32::from(*part) * alpha + 127) / 255) as u8;
        }
    }
    let mut small = imageops::resize(&photo, width, HEIGHT, FilterType::CatmullRom);
    for pixel in small.pixels_mut() {
        let alpha = u32::from(pixel[3]);
        for part in &mut pixel.0[..3] {
            let straight = (u32::from(*part) * 255 + alpha / 2).checked_div(alpha);
            *part = straight.unwrap_or(0).min(255) as u8;
        }
    }
    small
}

fn draw_svg(bytes: &[u8]) -> Result<RgbaImage, String> {
    if bytes.starts_with(&[0x1f, 0x8b]) {
        return Err("Chưa dùng được SVG nén (svgz). Hãy lưu thành SVG thường.".into());
    }
    let tree = parse_svg(&files::decode(bytes).ok_or(UNREADABLE)?)?;
    let size = tree.size();
    let width = width_for(size.width(), size.height())?;
    let mut canvas = tiny_skia::Pixmap::new(width, HEIGHT).ok_or(UNREADABLE)?;
    let scale = tiny_skia::Transform::from_scale(
        width as f32 / size.width(),
        HEIGHT as f32 / size.height(),
    );
    resvg::render(&tree, scale, &mut canvas.as_mut());
    let straight = canvas.pixels().iter().flat_map(|pixel| {
        let colour = pixel.demultiply();
        [colour.red(), colour.green(), colour.blue(), colour.alpha()]
    });
    RgbaImage::from_raw(width, HEIGHT, straight.collect()).ok_or_else(|| UNREADABLE.into())
}

fn parse_svg(text: &str) -> Result<usvg::Tree, String> {
    let options = usvg::roxmltree::ParsingOptions {
        allow_dtd: true,
        ..Default::default()
    };
    let document =
        usvg::roxmltree::Document::parse_with_options(text, options).map_err(|_| UNREADABLE)?;
    // Wherever it is, a `use` could draw it.
    let has = |name: &str| {
        document
            .descendants()
            .any(|node| node.is_element() && node.tag_name().name() == name)
    };
    // A file of 320 bytes with a huge pattern took 6.8 GB to draw.
    if has("pattern") {
        return Err(
            "Không vẽ được SVG có hoạ tiết lặp. Hãy xuất nó thành PNG rồi chọn lại.".into(),
        );
    }
    if has("image") {
        return Err("SVG này có ảnh lồng bên trong. Hãy xuất nó thành PNG rồi chọn lại.".into());
    }
    // Loads the system's fonts, which takes a second, only once there is text to write.
    let fonts = usvg::FontdbResolver::system();
    let nothing = usvg::ImageHrefResolver {
        resolve_data: Box::new(|_, _, _, _| None),
        resolve_string: Box::new(|_, _, _| None),
    };
    let resolvers = usvg::Resolvers {
        image_href: nothing,
        font: &fonts,
    };
    usvg::Tree::from_xmltree(&document, &usvg::Options::default(), &resolvers)
        .map_err(|_| UNREADABLE.into())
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
