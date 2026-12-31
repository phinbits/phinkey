//! The user's own picture as an icon: a PNG kept inside the settings as Base64 text. The settings
//! window makes it; imported settings can hold anything, so both shells take its bytes from here.

use std::ffi::{CStr, c_char};

/// What a picture is made to.
pub const HEIGHT: u32 = 128;
/// Four times as wide as high.
pub const MAX_WIDTH: u32 = 4 * HEIGHT;
/// Room for the largest picture with nothing compressed. Keep in step with `vkey.h`.
const MAX_BYTES: usize = 300_000;
const DIGITS: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/// The bytes of a PNG no larger than what the settings window makes, or nothing.
pub fn png(value: &str) -> Option<Vec<u8>> {
    if value.len() > MAX_BYTES / 3 * 4 {
        return None;
    }
    let bytes = decode(value)?;
    // The signature, then the header chunk with the two sides.
    let sides = bytes.strip_prefix(b"\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR")?;
    let side = |at: usize| Some(u32::from_be_bytes(sides.get(at..at + 4)?.try_into().ok()?));
    let fits = (1..=MAX_WIDTH).contains(&side(0)?) && (1..=HEIGHT).contains(&side(4)?);
    fits.then_some(bytes)
}

/// The text that stands for a PNG in the settings.
pub fn encode(bytes: &[u8]) -> String {
    let mut text = String::with_capacity(bytes.len().div_ceil(3) * 4);
    for chunk in bytes.chunks(3) {
        let mut three = [0; 4];
        three[1..1 + chunk.len()].copy_from_slice(chunk);
        let all = u32::from_be_bytes(three);
        for at in 0..4 {
            let digit = DIGITS[(all >> (18 - 6 * at)) as usize & 63];
            text.push(if at <= chunk.len() {
                char::from(digit)
            } else {
                '='
            });
        }
    }
    text
}

fn decode(text: &str) -> Option<Vec<u8>> {
    if !text.len().is_multiple_of(4) {
        return None;
    }
    let body = text.trim_end_matches('=');
    if text.len() - body.len() > 2 {
        return None;
    }
    let mut bytes = Vec::with_capacity(body.len() / 4 * 3 + 2);
    let (mut waiting, mut bits) = (0u32, 0);
    for letter in body.bytes() {
        let digit = DIGITS.iter().position(|&each| each == letter)?;
        (waiting, bits) = (waiting << 6 | digit as u32, bits + 6);
        if bits >= 8 {
            bits -= 8;
            bytes.push((waiting >> bits) as u8);
        }
    }
    Some(bytes)
}

/// Writes the PNG of an icon's value to `out` and returns its length, or 0 when the value holds none.
///
/// # Safety
/// `value` must be null or a NUL-terminated string, and `out` writable for `VK_PICTURE_MAX` bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_picture_png(value: *const c_char, out: *mut u8) -> usize {
    let text = (!value.is_null()).then(|| unsafe { CStr::from_ptr(value) }.to_str().ok());
    let Some(bytes) = text.flatten().and_then(png) else {
        return 0;
    };
    unsafe { std::ptr::copy_nonoverlapping(bytes.as_ptr(), out, bytes.len()) };
    bytes.len()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn header(width: u32, height: u32) -> Vec<u8> {
        let start = b"\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR";
        [&start[..], &width.to_be_bytes(), &height.to_be_bytes()].concat()
    }

    #[test]
    fn base64_is_the_usual_one_and_goes_both_ways() {
        for (bytes, text) in [
            (&b""[..], ""),
            (b"f", "Zg=="),
            (b"fo", "Zm8="),
            (b"foo", "Zm9v"),
        ] {
            assert_eq!(encode(bytes), text);
            assert_eq!(decode(text).as_deref(), Some(bytes));
        }
        let all: Vec<u8> = (0..=255).collect();
        assert_eq!(decode(&encode(&all)), Some(all));
        for bad in ["Zg", "Z===", "Zm=v", "Zm9 ", "C:\\a.png"] {
            assert_eq!(decode(bad), None, "{bad}");
        }
    }

    #[test]
    fn only_a_png_of_our_size_is_given_out() {
        for (width, height) in [(1, 1), (MAX_WIDTH, HEIGHT)] {
            let bytes = header(width, height);
            assert_eq!(png(&encode(&bytes)), Some(bytes));
        }
        for bad in [
            header(MAX_WIDTH + 1, 1),
            header(1, HEIGHT + 1),
            header(0, 1),
            header(1, 1)[..20].to_vec(),
            b"GIF89a and the rest of another picture".to_vec(),
            [header(1, 1), vec![0; MAX_BYTES]].concat(),
        ] {
            assert_eq!(png(&encode(&bad)), None);
        }
        for old_path in [
            "",
            "/Users/a/b.png",
            "C:\\pictures\\a.png",
            "\\\\server\\a.png",
        ] {
            assert_eq!(png(old_path), None, "{old_path}");
        }
    }
}
