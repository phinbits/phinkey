//! The files the user picks.

use std::fs;
use std::path::Path;

use serde_json::Value;

const LARGEST: u64 = 16 << 20;

/// Reads UTF-8 or UTF-16: UniKey on Windows writes both.
pub fn read_text(path: &Path) -> Result<String, String> {
    let failed = |error: std::io::Error| format!("Không đọc được tệp: {error}");
    if fs::metadata(path).map_err(failed)?.len() > LARGEST {
        return Err("Tệp này quá lớn để đọc.".into());
    }
    decode(&fs::read(path).map_err(failed)?)
        .ok_or_else(|| "Tệp này không phải văn bản UTF-8 hay UTF-16.".into())
}

pub fn decode(bytes: &[u8]) -> Option<String> {
    let wide = |rest: &[u8], unit: fn([u8; 2]) -> u16| {
        let (pairs, left) = rest.as_chunks::<2>();
        let units: Vec<u16> = pairs.iter().map(|pair| unit(*pair)).collect();
        left.is_empty().then(|| String::from_utf16(&units).ok())?
    };
    match bytes {
        [0xFF, 0xFE, rest @ ..] => wide(rest, u16::from_le_bytes),
        [0xFE, 0xFF, rest @ ..] => wide(rest, u16::from_be_bytes),
        [0xEF, 0xBB, 0xBF, rest @ ..] => String::from_utf8(rest.to_vec()).ok(),
        _ => String::from_utf8(bytes.to_vec()).ok(),
    }
}

/// PhinKey gives what is missing its default, so a file of another kind would reset everything.
pub fn read_settings(path: &Path) -> Result<Value, String> {
    let settings: Option<Value> = serde_json::from_str(&read_text(path)?).ok();
    settings
        .filter(|settings| settings["macros"].is_object())
        .ok_or_else(|| "Tệp này không phải là cài đặt của PhinKey.".into())
}

/// Through a second file, so that a full disk can't leave half of one behind.
pub fn write_settings(path: &Path, settings: &Value) -> Result<(), String> {
    let part = path.with_extension("json.part");
    let done = fs::write(&part, format!("{settings:#}\n")).and_then(|()| fs::rename(&part, path));
    done.map_err(|error| format!("Chưa xuất được cài đặt: {error}"))
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn text_is_read_in_every_encoding_unikey_writes() {
        let text = "vn:Việt Nam";
        let le: Vec<u8> = text.encode_utf16().flat_map(u16::to_le_bytes).collect();
        let be: Vec<u8> = text.encode_utf16().flat_map(u16::to_be_bytes).collect();
        for bytes in [
            text.as_bytes().to_vec(),
            [&[0xEF, 0xBB, 0xBF], text.as_bytes()].concat(),
            [&[0xFF, 0xFE][..], &le].concat(),
            [&[0xFE, 0xFF][..], &be].concat(),
        ] {
            assert_eq!(decode(&bytes).as_deref(), Some(text));
        }
        assert_eq!(decode(&[0xFF, 0xFE, 0x41]), None);
        assert_eq!(decode(&[0xC3]), None);
    }

    #[test]
    fn exported_settings_come_back_and_other_files_do_not() {
        let folder = std::env::temp_dir().join(format!("phinkey-files-{}", std::process::id()));
        fs::create_dir_all(&folder).unwrap();
        let path = folder.join("settings.json");
        let settings = json!({"macros": {"vn": "Việt Nam"}, "method": "vni"});
        write_settings(&path, &settings).unwrap();
        assert_eq!(read_settings(&path), Ok(settings));
        for bad in ["", "[]", "{}", r#"{"macros":1}"#] {
            fs::write(&path, bad).unwrap();
            assert!(read_settings(&path).is_err(), "{bad}");
        }
        fs::remove_dir_all(&folder).unwrap();
    }
}
