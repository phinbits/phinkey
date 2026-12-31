use std::fs;
use std::io::Cursor;
use std::path::PathBuf;

use image::{DynamicImage, ImageFormat, Rgba, RgbaImage};
use vkey_core::picture;

use super::*;

struct Folder(PathBuf);

impl Folder {
    fn new(name: &str) -> Folder {
        let path = std::env::temp_dir().join(format!("phinkey-{name}-{}", std::process::id()));
        fs::create_dir_all(&path).unwrap();
        Folder(path)
    }

    fn read(&self, name: &str, content: &[u8]) -> Result<OwnPicture, String> {
        let path = self.0.join(name);
        fs::write(&path, content).unwrap();
        read(&path)
    }
}

impl Drop for Folder {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

fn svg(size: &str, inside: &str) -> Vec<u8> {
    format!(r#"<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {size}">{inside}</svg>"#)
        .into_bytes()
}

fn drawn(picture: &OwnPicture) -> RgbaImage {
    let png = picture::png(&picture.value).expect("a picture both shells take");
    image::load_from_memory(&png).unwrap().into_rgba8()
}

#[test]
fn every_picture_becomes_a_png_of_our_height() {
    let folder = Folder::new("formats");
    let square = folder
        .read(
            "a.svg",
            &svg("10 10", r#"<rect width="10" height="10" fill="red"/>"#),
        )
        .unwrap();
    assert_eq!(drawn(&square).dimensions(), (128, 128));
    assert_eq!(drawn(&square).get_pixel(64, 64).0, [255, 0, 0, 255]);
    let wide = RgbaImage::from_pixel(64, 16, Rgba([0, 90, 200, 255]));
    for (name, format) in [
        ("a.png", ImageFormat::Png),
        ("a.jpg", ImageFormat::Jpeg),
        ("a.gif", ImageFormat::Gif),
        ("a.bmp", ImageFormat::Bmp),
        ("a.ico", ImageFormat::Ico),
    ] {
        let path = folder.0.join(name);
        let written = if format == ImageFormat::Jpeg {
            DynamicImage::from(wide.clone()).into_rgb8().save(&path)
        } else {
            wide.save_with_format(&path, format)
        };
        written.unwrap();
        let picture = super::read(&path).unwrap();
        assert_eq!(drawn(&picture).dimensions(), (512, 128), "{name}");
        assert!(!picture.is_one_colour);
    }
}

#[test]
fn black_or_white_pictures_take_the_colour_of_the_bar() {
    let folder = Folder::new("colours");
    let circle = |fill: &str| {
        let inside = format!(r#"<circle cx="5" cy="5" r="4" fill="{fill}"/>"#);
        folder.read("a.svg", &svg("10 10", &inside)).unwrap()
    };
    for (fill, one_colour) in [
        ("currentColor", true),
        ("#202020", true),
        ("white", true),
        ("#808080", false),
        ("red", false),
    ] {
        assert_eq!(circle(fill).is_one_colour, one_colour, "{fill}");
    }
}

#[test]
fn text_in_an_svg_is_written() {
    let folder = Folder::new("text");
    let text = svg("20 10", r#"<text x="1" y="9" font-size="10">VN</text>"#);
    assert!(folder.read("a.svg", &text).is_ok());
}

#[test]
fn an_answer_that_is_no_picture_of_ours_is_not_taken() {
    let mut png = Cursor::new(Vec::new());
    RgbaImage::new(513, 128)
        .write_to(&mut png, ImageFormat::Png)
        .unwrap();
    for bad in [png.into_inner(), b"why".to_vec(), Vec::new()] {
        assert!(checked(&bad).is_err());
    }
}

#[test]
fn what_can_hurt_or_reach_outside_is_refused() {
    let folder = Folder::new("hostile");
    let pattern = r#"<pattern id="p" width="1e5" height="1e5"/>"#;
    let hidden = format!(r##"<defs><g id="g">{pattern}</g></defs><use href="#g"/>"##);
    let entity = format!(
        "<!DOCTYPE svg [<!ENTITY p '<pattern id=\"p\"/>'>]>{}",
        String::from_utf8(svg("1 1", "&p;")).unwrap()
    );
    for bad in [
        svg("1 1", pattern),
        svg("1 1", &hidden),
        entity.into_bytes(),
        svg("1 1", r#"<image href="/etc/hosts" width="1" height="1"/>"#),
        svg("41 10", r#"<rect width="41" height="10"/>"#),
        svg("10 10", ""),
        vec![0x1f, 0x8b, 8, 0],
        b"not a picture".to_vec(),
        vec![b' '; (LARGEST_SVG + 1) as usize],
    ] {
        let said = folder.read("a.svg", &bad).err().expect("refused");
        assert!(!said.is_empty());
    }
    // A header that claims far more pixels than the file holds.
    let mut huge = Vec::new();
    RgbaImage::new(1, 1)
        .write_to(&mut Cursor::new(&mut huge), ImageFormat::Bmp)
        .unwrap();
    huge[18..22].copy_from_slice(&60_000u32.to_le_bytes());
    huge[22..26].copy_from_slice(&60_000u32.to_le_bytes());
    assert!(folder.read("a.bmp", &huge).is_err());
    assert!(folder.read("a.png", b"not a picture").is_err());
}
