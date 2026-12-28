//! Shorthand such as `rcm` or `:->`, looked up when the word ends.

use std::collections::BTreeMap;

pub type Table = BTreeMap<String, String>;

/// Finds the longest macro that ends `token`. Returns its length in characters and its text.
///
/// A macro that starts with a letter or digit must start a word, so `rcm` doesn't fire in `arcm`, and
/// must not go on with a name, so `vn` doesn't fire in `a.vn` or `a@vn`.
pub fn find<'a>(table: &'a Table, token: &str) -> Option<(usize, &'a str)> {
    suffixes(token).find_map(|part| {
        table
            .get(part)
            .map(|value| (part.chars().count(), value.as_str()))
    })
}

/// Whether typing `next` could still be spelling out a longer macro, as `>` after `:-`.
pub fn continues(table: &Table, token: &str, next: char) -> bool {
    suffixes(token).any(|part| {
        let longer = format!("{part}{next}");
        table
            .range(longer.clone()..)
            .next()
            .is_some_and(|(key, _)| key.starts_with(&longer))
    })
}

fn suffixes(token: &str) -> impl Iterator<Item = &str> {
    let (mut before, mut last) = (' ', ' ');
    token.char_indices().filter_map(move |(at, ch)| {
        let in_name = matches!(last, '.' | '@' | '_') && before.is_alphanumeric();
        let starts = !ch.is_alphanumeric() || !(last.is_alphanumeric() || in_name);
        (before, last) = (last, ch);
        starts.then(|| &token[at..])
    })
}

/// Writes the table as a file to edit by hand: UTF-8 with a BOM, one `name:text` per line, and
/// `header` as comments on top. `from_text` reads every table back as it was.
pub fn to_text(table: &Table, header: &str) -> String {
    let mut text = String::from("\u{feff}");
    for line in header.lines() {
        text.push_str(&format!("# {line}\r\n"));
    }
    for (key, value) in table {
        let key = escaped(key).replace(':', "\\:");
        // Or the line would be a comment.
        let mark = if key.starts_with('#') { "\\" } else { "" };
        text.push_str(&format!("{mark}{key}:{}\r\n", escaped(value)));
    }
    text
}

/// Reads what `to_text` wrote, edited or not. The error is the number of the first line that can't
/// be read or repeats a name, or 0 for a file with nothing in it, which may be half saved.
pub fn from_text(bytes: &[u8]) -> Result<Table, u32> {
    let text = std::str::from_utf8(bytes).map_err(|e| line_of(&bytes[..e.valid_up_to()]))?;
    let text = text.strip_prefix('\u{feff}').unwrap_or(text);
    if text.trim().is_empty() {
        return Err(0);
    }
    let mut table = Table::new();
    for (number, line) in (1..).zip(text.lines()) {
        if line.starts_with('#') || line.trim().is_empty() {
            continue;
        }
        let (key, value) = entry(line).ok_or(number)?;
        if table.insert(key, value).is_some() {
            return Err(number);
        }
    }
    Ok(table)
}

fn line_of(before: &[u8]) -> u32 {
    1 + before.iter().filter(|&&byte| byte == b'\n').count() as u32
}

fn escaped(text: &str) -> String {
    text.replace('\\', "\\\\")
        .replace('\n', "\\n")
        .replace('\r', "\\r")
        .replace('\0', "\\0")
}

/// Splits at the first `:` that no backslash stands before. `None` when there is none, or a
/// backslash stands before something else.
fn entry(line: &str) -> Option<(String, String)> {
    let mut key = None;
    let mut part = String::new();
    let mut chars = line.chars();
    while let Some(ch) = chars.next() {
        match ch {
            '\\' => part.push(match chars.next()? {
                'n' => '\n',
                'r' => '\r',
                '0' => '\0',
                escaped @ ('\\' | ':' | '#') => escaped,
                _ => return None,
            }),
            ':' if key.is_none() => key = Some(std::mem::take(&mut part)),
            _ => part.push(ch),
        }
    }
    Some((key?, part))
}

/// Reads an EVKey (`key||text`) or UniKey (`key:text`) macro file.
pub fn parse_file(content: &str) -> Table {
    let content = content.trim_start_matches('\u{feff}');
    let lines = || content.lines().filter(|line| !is_header(line));
    // A UniKey macro may itself type `||`.
    let count = |separator| lines().filter(|line| line.contains(separator)).count();
    let separator = if count("||") * 2 > count(":").max(1) {
        "||"
    } else {
        ":"
    };
    // Control characters would press keys, such as Enter for a stray `\r`.
    let clean = |text: &str| text.replace(|ch: char| ch.is_control() && ch != '\t', "");
    lines()
        .filter_map(|line| line.split_once(separator))
        .map(|(key, value)| (clean(key), clean(value)))
        .filter(|(key, value)| {
            !key.is_empty() && !key.contains(char::is_whitespace) && !value.is_empty()
        })
        .collect()
}

fn is_header(line: &str) -> bool {
    line.contains("<<<version=") || line.starts_with(";DO NOT DELETE")
}

#[cfg(test)]
mod tests {
    use super::*;

    fn table(entries: &[(&str, &str)]) -> Table {
        let owned = |(key, value): &(&str, &str)| (key.to_string(), value.to_string());
        entries.iter().map(owned).collect()
    }

    #[test]
    fn every_table_comes_back_from_its_file() {
        let hard = table(&[
            (":->", "→"),
            ("#tag", "# not a comment"),
            ("a\\:b", "C:\\new\\"),
            ("two\nlines", "one\r\ntwo\0"),
            (" spaced ", "\ttext "),
            ("", ""),
            ("vn", "Việt Nam"),
        ]);
        let text = to_text(&hard, "Chú thích\n:->");
        assert!(text.starts_with("\u{feff}# Chú thích\r\n# :->\r\n"));
        assert_eq!(from_text(text.as_bytes()), Ok(hard));
        let empty = to_text(&Table::new(), "Chú thích");
        assert_eq!(from_text(empty.as_bytes()), Ok(Table::new()));
    }

    #[test]
    fn a_hand_written_file_is_read() {
        let text = "vn:Việt Nam\n\n# chú thích\nurl:http://a.b\n";
        let wanted = table(&[("vn", "Việt Nam"), ("url", "http://a.b")]);
        assert_eq!(from_text(text.as_bytes()), Ok(wanted));
    }

    #[test]
    fn a_bad_file_names_its_line() {
        for (bytes, line) in [
            (&b""[..], 0),
            (b"\xef\xbb\xbf\r\n \r\n", 0),
            (b"a:b\nhalf", 2),
            (b"a:b\\", 1),
            (b"a:C:\\Users", 1),
            (b"a:b\na:c", 2),
            (b"a:b\nc:\xff", 2),
        ] {
            assert_eq!(from_text(bytes), Err(line), "{bytes:?}");
        }
    }
}
