//! What the Gõ tắt tab knows about the list: its order, the search, and which names are allowed.

use serde_json::Value;

#[derive(Clone, Debug, PartialEq)]
pub struct Macro {
    pub key: String,
    pub text: String,
}

/// Case and marks don't matter to the search, so "dien" finds "điện".
pub fn matching(macros: &Value, search: &str) -> Vec<Macro> {
    let wanted = plain(search);
    let macros = macros.as_object().into_iter().flatten();
    let macros = macros.map(|(key, text)| Macro {
        key: key.clone(),
        text: text.as_str().unwrap_or_default().to_owned(),
    });
    macros
        .filter(|each| plain(&each.key).contains(&wanted) || plain(&each.text).contains(&wanted))
        .collect()
}

/// Why this can't be saved. `original` is the name it had, empty for a new one.
pub fn problem(name: &str, text: &str, original: &str, macros: &Value) -> Option<String> {
    // A macro runs when a space is typed, so its name can't hold one.
    if name.is_empty() || name.contains(char::is_whitespace) {
        return Some("Hãy nhập từ viết tắt không có dấu cách.".into());
    }
    if name != original && macros.get(name).is_some() {
        return Some(format!(
            "Đã có từ viết tắt “{name}”. Hãy nhập từ khác, hoặc sửa mục đó."
        ));
    }
    text.is_empty()
        .then(|| "Hãy nhập nội dung cho từ viết tắt này.".into())
}

fn plain(text: &str) -> String {
    const FAMILIES: [(char, &str); 7] = [
        ('a', "àáảãạăằắẳẵặâầấẩẫậ"),
        ('d', "đ"),
        ('e', "èéẻẽẹêềếểễệ"),
        ('i', "ìíỉĩị"),
        ('o', "òóỏõọôồốổỗộơờớởỡợ"),
        ('u', "ùúủũụưừứửữự"),
        ('y', "ỳýỷỹỵ"),
    ];
    let lower = text.chars().flat_map(char::to_lowercase);
    lower
        // Text from some programs holds the marks apart from their letters.
        .filter(|letter| !('\u{300}'..='\u{36F}').contains(letter))
        .map(|letter| {
            if letter.is_whitespace() {
                return ' ';
            }
            let family = FAMILIES.iter().find(|(_, marked)| marked.contains(letter));
            family.map_or(letter, |(base, _)| *base)
        })
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn the_search_ignores_marks_and_case() {
        let macros = json!({"vn": "Đất nước\nViệt Nam", "ko": "không"});
        for found in ["VN", "dat nuoc", "ĐẤT", "nuoc viet", "vie\u{323}t"] {
            let keys: Vec<_> = matching(&macros, found)
                .into_iter()
                .map(|m| m.key)
                .collect();
            assert_eq!(keys, ["vn"], "{found}");
        }
        assert_eq!(matching(&macros, "").len(), 2);
        assert!(matching(&macros, "vietnam").is_empty());
    }

    #[test]
    fn a_macro_never_replaces_another_one() {
        let macros = json!({"vn": "Việt Nam", "ko": "không"});
        assert_eq!(problem("vn", "Việt Nam mới", "vn", &macros), None);
        assert_eq!(problem("vnn", "Việt Nam", "vn", &macros), None);
        // The core tells them apart.
        assert_eq!(problem("VN", "Việt Nam", "", &macros), None);
        for (name, text) in [
            ("ko", "x"),
            ("v n", "x"),
            ("a\u{a0}b", "x"),
            ("", "x"),
            ("vn", ""),
        ] {
            assert!(problem(name, text, "vn", &macros).is_some(), "{name:?}");
        }
    }
}
