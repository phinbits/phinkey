//! Pictures PhinKey draws, sent as {"width", "height", "rgba"} with the bytes in hex.

use rune::Pixels;
use serde_json::Value;

pub fn read(picture: &Value) -> Option<Pixels> {
    let side = |name: &str| u32::try_from(picture[name].as_u64()?).ok();
    let (width, height) = (side("width")?, side("height")?);
    let bytes = bytes(picture["rgba"].as_str()?)?;
    let wanted = (width as usize)
        .checked_mul(height as usize)?
        .checked_mul(4)?;
    (wanted > 0 && bytes.len() == wanted).then(|| Pixels::from_rgba(width, height, bytes))
}

fn bytes(hex: &str) -> Option<Vec<u8>> {
    let digit = |each: u8| char::from(each).to_digit(16).map(|digit| digit as u8);
    let (pairs, left) = hex.as_bytes().as_chunks::<2>();
    let bytes = pairs
        .iter()
        .map(|[high, low]| Some(digit(*high)? << 4 | digit(*low)?));
    left.is_empty().then(|| bytes.collect())?
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn only_whole_pictures_are_read() {
        assert_eq!(bytes("00fF7a"), Some(vec![0, 255, 0x7A]));
        assert_eq!((bytes("0"), bytes("0g")), (None, None));
        assert!(read(&json!({"width": 1, "height": 1, "rgba": "00ff7aff"})).is_some());
        for bad in [
            json!(null),
            json!({"width": 1, "height": 1, "rgba": "00ff"}),
            json!({"width": 0, "height": 0, "rgba": ""}),
            json!({"width": -1, "height": 1, "rgba": "00ff7aff"}),
        ] {
            assert!(read(&bad).is_none(), "{bad}");
        }
    }
}
