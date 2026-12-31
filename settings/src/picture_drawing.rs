//! Draws the bytes of a picked file as the PNG the settings keep. The file is untrusted and may take
//! any time and memory to draw, so this runs in a process of its own: see `picture_child.rs`.

use std::io::Cursor;

use image::imageops::{self, FilterType};
use image::{DynamicImage, ImageDecoder, ImageFormat, ImageReader, Limits, RgbaImage};
use resvg::{tiny_skia, usvg};
use vkey_core::picture::{HEIGHT, MAX_WIDTH};

use crate::files;

/// More than a phone's largest photo.
const MOST_PIXELS: u64 = 64_000_000;
const MOST_MEMORY: u64 = 256 << 20;

pub const UNREADABLE: &str =
    "Không đọc được ảnh này. Hãy chọn tệp PNG, JPG, GIF, BMP, ICO hoặc SVG.";
const TOO_WIDE: &str = "Ảnh này quá dài: chiều ngang tối đa gấp 4 lần chiều cao.";
const TOO_MANY_PIXELS: &str = "Ảnh này quá lớn. Hãy thu nhỏ nó rồi chọn lại.";

#[derive(Clone, Copy)]
pub enum Source {
    Svg,
    Photo,
}

pub fn png(source: Source, bytes: &[u8]) -> Result<Vec<u8>, String> {
    let drawn = match source {
        Source::Svg => draw_svg(bytes)?,
        Source::Photo => draw_photo(bytes)?,
    };
    if drawn.pixels().all(|pixel| pixel[3] == 0) {
        return Err("Ảnh này trống, không có gì để hiện.".into());
    }
    let mut png = Cursor::new(Vec::new());
    drawn
        .write_to(&mut png, ImageFormat::Png)
        .map_err(|error| format!("Chưa đổi được ảnh: {error}"))?;
    Ok(png.into_inner())
}

/// The width that goes with our height.
fn width_for(width: f32, height: f32) -> Result<u32, String> {
    if width * HEIGHT as f32 > MAX_WIDTH as f32 * height {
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
