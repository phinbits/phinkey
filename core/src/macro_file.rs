//! The macro table as a file: go-tat.txt, and the lists of EVKey and UniKey.

use std::collections::BTreeMap;

use crate::macros::Table;

/// What a line may be trimmed of. A `\r` is what is left of a Windows line end.
const BLANKS: [char; 3] = [' ', '\t', '\r'];

/// Why a file can't be read, so that the table in use stays.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Problem {
    /// Nothing in it, which may be half saved.
    Blank,
    NotUtf8,
    NoEquals,
    NoName,
    NoText,
    /// A macro runs when a space is typed, so its name can't hold one.
    Space,
    Twice {
        name: String,
        first: u32,
    },
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct BadLine {
    /// 0 for a blank file.
    pub line: u32,
    pub problem: Problem,
}

enum Line {
    Comment,
    Entry(String, String),
    Bad(Problem),
}

/// The table as a file to edit by hand: UTF-8 with a BOM and one `name = text` per line. A new file
/// gets `header` as comments on top. `old`, what the file holds, keeps its comments, order and every
/// line whose macro is the same. `from_text` reads every macro that can fire back as it was.
pub fn to_text(table: &Table, header: &str, old: &str) -> String {
    let old = old.strip_prefix('\u{feff}').unwrap_or(old);
    let mut left = writable(table);
    let mut text = String::from("\u{feff}");
    keep_lines(&mut text, old, &mut left);
    // Nothing of `old` is left, or there was none: a file gets its header rather than being blank.
    if text.trim_start_matches('\u{feff}').trim().is_empty() {
        text = top(header);
    }
    for (name, value) in &left {
        text.push_str(&format!("{}\r\n", entry_line(name, value)));
    }
    text
}

/// The start of a new file.
fn top(header: &str) -> String {
    let mut text = String::from("\u{feff}");
    for line in header.lines() {
        let gap = if line.is_empty() { "" } else { " " };
        text.push_str(&format!("#{gap}{line}\r\n"));
    }
    text.push_str("\r\n");
    text
}

/// Without what a file can't say: control characters would press keys, and a name that is empty or
/// holds a space never fires.
fn writable(table: &Table) -> Table {
    table
        .iter()
        .map(|(name, value)| (clean(name), clean(value)))
        .filter(|(name, value)| fires(name, value))
        .collect()
}

fn fires(name: &str, value: &str) -> bool {
    !name.is_empty() && !name.contains(char::is_whitespace) && !value.is_empty()
}

fn clean(text: &str) -> String {
    text.replace(|ch: char| ch.is_control() && !matches!(ch, '\n' | '\t'), "")
}

/// Adds the lines of `old` that still hold to `text`, and takes their macros out of `left`.
fn keep_lines(text: &mut String, old: &str, left: &mut Table) {
    for line in old.split_inclusive('\n') {
        let bare = line.trim_end_matches(['\r', '\n']);
        let Line::Entry(name, value) = read_line(bare) else {
            text.push_str(line);
            continue;
        };
        match left.remove(&name) {
            Some(new) if new == value => text.push_str(line),
            Some(new) => {
                text.push_str(&entry_line(&name, &new));
                text.push_str(&line[bare.len()..]);
            }
            None => {}
        }
    }
    if !left.is_empty() && !text.ends_with(['\n', '\u{feff}']) {
        text.push_str("\r\n");
    }
}

/// A name is written as it is, unless the line would then be read as a comment or lose its start.
fn entry_line(name: &str, value: &str) -> String {
    let mark = if needs_mark(name) { "\\" } else { "" };
    format!("{mark}{name} = {}", escaped(value))
}

/// Whether a backslash goes before the name, or one that is there is taken off.
fn needs_mark(name: &str) -> bool {
    name.trim_start_matches('\\').starts_with(['#', '\u{feff}'])
}

/// A backslash is doubled only where it would be read as something else. Spaces at either end of a
/// text get a backslash outside them, or they would be trimmed.
fn escaped(text: &str) -> String {
    let mut out = String::new();
    for (at, ch) in text.char_indices() {
        match ch {
            '\n' => out.push_str("\\n"),
            '\\' if match text[at + 1..].chars().next() {
                Some('\\' | 'n' | '\n') => true,
                Some(' ' | '\t') => at == 0,
                Some(_) => false,
                None => text[..at].ends_with(BLANKS),
            } =>
            {
                out.push_str("\\\\");
            }
            _ => out.push(ch),
        }
    }
    if text.starts_with(BLANKS) {
        out.insert(0, '\\');
    }
    if text.ends_with(BLANKS) {
        out.push('\\');
    }
    out
}

/// Reads what `to_text` wrote, edited or not.
pub fn from_text(bytes: &[u8]) -> Result<Table, BadLine> {
    let bad = |line, problem| BadLine { line, problem };
    let text = std::str::from_utf8(bytes)
        .map_err(|e| bad(line_of(&bytes[..e.valid_up_to()]), Problem::NotUtf8))?;
    let text = text.strip_prefix('\u{feff}').unwrap_or(text);
    if text.trim().is_empty() {
        return Err(bad(0, Problem::Blank));
    }
    let mut table = Table::new();
    let mut lines = BTreeMap::new();
    for (number, line) in (1..).zip(text.lines()) {
        match read_line(line) {
            Line::Comment => {}
            Line::Bad(problem) => return Err(bad(number, problem)),
            Line::Entry(name, value) => {
                if let Some(first) = lines.insert(name.clone(), number) {
                    return Err(bad(number, Problem::Twice { name, first }));
                }
                table.insert(name, value);
            }
        }
    }
    Ok(table)
}

fn line_of(before: &[u8]) -> u32 {
    1 + before.iter().filter(|&&byte| byte == b'\n').count() as u32
}

fn read_line(line: &str) -> Line {
    // A list pasted from elsewhere may bring its BOM along.
    let line = line.trim_start_matches('\u{feff}').trim_matches(BLANKS);
    if line.is_empty() || line.starts_with('#') {
        return Line::Comment;
    }
    let parts = split(line);
    // The first line of an EVKey or UniKey list, which has spaces where a name would be.
    let named = parts.is_some_and(|(name, _)| !name.contains(char::is_whitespace));
    if !named && is_header(line) {
        return Line::Comment;
    }
    let Some((name, value)) = parts else {
        return Line::Bad(if line.starts_with('=') {
            Problem::NoName
        } else {
            Problem::NoEquals
        });
    };
    let name = clean(
        name.strip_prefix('\\')
            .filter(|_| needs_mark(name))
            .unwrap_or(name),
    );
    let value = clean(&unescaped(value.trim_start_matches(BLANKS)));
    if name.contains(char::is_whitespace) {
        Line::Bad(Problem::Space)
    } else if name.is_empty() {
        Line::Bad(Problem::NoName)
    } else if value.is_empty() {
        Line::Bad(Problem::NoText)
    } else {
        Line::Entry(name, value)
    }
}

/// The name and the text of a line. A first word followed by ` = ` is the name, whatever it holds.
/// Else the first `=` or `:` ends it, unless it starts the line, as in `:vn:Việt Nam`.
fn split(line: &str) -> Option<(&str, &str)> {
    spaced(line).or_else(|| {
        let (at, _) = line
            .char_indices()
            .find(|&(at, ch)| at > 0 && matches!(ch, '=' | ':'))?;
        Some((line[..at].trim_end_matches(BLANKS), &line[at + 1..]))
    })
}

fn spaced(line: &str) -> Option<(&str, &str)> {
    let (word, rest) = line.split_once([' ', '\t'])?;
    let value = rest.trim_start_matches(BLANKS).strip_prefix('=')?;
    (value.is_empty() || value.starts_with(BLANKS)).then_some((word, value))
}

/// Undoes `escaped`. A backslash before anything else is just a backslash, as in `C:\Users`.
fn unescaped(part: &str) -> String {
    let mut out = String::new();
    let mut chars = part.char_indices();
    while let Some((at, ch)) = chars.next() {
        if ch != '\\' {
            out.push(ch);
            continue;
        }
        let after = &part[at + 1..];
        match after.chars().next() {
            Some(next @ ('\\' | 'n')) => {
                out.push(if next == 'n' { '\n' } else { next });
                chars.next();
            }
            // Marks the spaces next to it as part of the text.
            _ if at == 0 && after.starts_with(BLANKS) => {}
            None if part[..at].ends_with(BLANKS) => {}
            _ => out.push('\\'),
        }
    }
    out
}

/// Reads a file to import. An EVKey or UniKey list starts with its header line and its text is
/// literal, so only a line that can't be read that way is read as ours, such as one added by hand.
/// Without that line, a file that is mostly `||` is EVKey's and any other is read as ours. Lines that
/// can't be read are left out.
pub fn parse_file(content: &str) -> Table {
    let content = content.trim_start_matches('\u{feff}');
    let filled = || content.lines().filter(|line| !line.trim().is_empty());
    let listed = filled()
        .next()
        .is_some_and(|line| is_header(line.trim_matches(BLANKS)));
    let doubled = filled().filter(|line| line.contains("||")).count() * 2 > filled().count();
    if !listed && !doubled {
        return content.lines().filter_map(our_entry).collect();
    }
    let lines = || content.lines().filter(|line| !is_header(line));
    // A UniKey macro may itself type `||`.
    let count = |separator| lines().filter(|line| line.contains(separator)).count();
    let separator = if count("||") * 2 > count(":").max(1) {
        "||"
    } else {
        ":"
    };
    let literal = |line: &str| {
        let (name, value) = line.split_once(separator)?;
        // Control characters would press keys, such as Enter for a stray `\r`.
        let (name, value) = (clean(name), clean(value));
        fires(&name, &value).then_some((name, value))
    };
    lines()
        .filter_map(|line| literal(line).or_else(|| our_entry(line).filter(|_| listed)))
        .collect()
}

fn our_entry(line: &str) -> Option<(String, String)> {
    match read_line(line) {
        Line::Entry(name, value) => Some((name, value)),
        Line::Comment | Line::Bad(_) => None,
    }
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

    /// Every string of up to `length` of these characters.
    fn strings(alphabet: &[char], length: u32) -> Vec<String> {
        let mut all = vec![String::new()];
        let mut from = 0;
        for _ in 0..length {
            let to = all.len();
            for at in from..to {
                for &ch in alphabet {
                    all.push(format!("{}{ch}", all[at]));
                }
            }
            from = to;
        }
        all.split_off(1)
    }

    #[test]
    fn every_macro_comes_back_from_its_file() {
        let name_parts = ['a', 'n', '=', ':', '#', '\\', ';', '\u{feff}'];
        let text_parts = ['a', 'n', '=', '#', '\\', ' ', '\t', '\n'];
        for name in strings(&name_parts, 4) {
            let one = table(&[(&name, "x")]);
            let text = to_text(&one, "", "");
            assert_eq!(from_text(text.as_bytes()), Ok(one), "{text:?}");
        }
        for value in strings(&text_parts, 4) {
            let one = table(&[("a", &value)]);
            let text = to_text(&one, "", "");
            assert_eq!(from_text(text.as_bytes()), Ok(one), "{text:?}");
        }
        let hard = table(&[
            (":->", "→"),
            (";DO", "NOT DELETE <<<version=3>>>"),
            ("x", "<<<version=3>>>"),
            ("vn", "Việt Nam\u{a0}"),
        ]);
        let text = to_text(&hard, "Chú thích\n\n=>", "");
        assert!(text.starts_with("\u{feff}# Chú thích\r\n#\r\n# =>\r\n"));
        assert_eq!(from_text(text.as_bytes()), Ok(hard));
        let empty = to_text(&Table::new(), "Chú thích", "");
        assert_eq!(from_text(empty.as_bytes()), Ok(Table::new()));
    }

    #[test]
    fn what_a_file_cant_say_is_left_out() {
        let odd = table(&[("a", "one\r\ntwo\0"), ("b c", "x"), ("d", "\u{1b}")]);
        let text = to_text(&odd, "", "");
        assert_eq!(from_text(text.as_bytes()), Ok(table(&[("a", "one\ntwo")])));
    }

    #[test]
    fn a_hand_written_file_is_read() {
        let text = " vn  =  Việt Nam \r\n\n  # chú thích\n\
                    ;DO NOT DELETE THIS LINE*** version=1 ***\n\
                    Không được xoá dòng này<<<version=3>>>\n\
                    pt = x = 5\nweb = https://a.vn/?id=1\na=b = xyz\n:smile: = 🙂\n=> = ⇒\n\
                    ko=không\nuni:Việt Nam\n:vn:Việt Nam\nurl:http://a?b=c\nold:x = 5\n\
                    gap =x\ndir = C:\\Users\\\nnew = C:\\\\new\nshrug = ¯\\_(ツ)_/¯\n\
                    sig = \\  Thân \\\n\\#tag = t\n\u{feff}end\t=\tlast";
        let wanted = table(&[
            ("vn", "Việt Nam"),
            ("pt", "x = 5"),
            ("web", "https://a.vn/?id=1"),
            ("a=b", "xyz"),
            (":smile:", "🙂"),
            ("=>", "⇒"),
            ("ko", "không"),
            ("uni", "Việt Nam"),
            (":vn", "Việt Nam"),
            ("url", "http://a?b=c"),
            ("old:x", "5"),
            ("gap", "x"),
            ("dir", "C:\\Users\\"),
            ("new", "C:\\new"),
            ("shrug", "¯\\_(ツ)_/¯"),
            ("sig", "  Thân "),
            ("#tag", "t"),
            ("end", "last"),
        ]);
        assert_eq!(from_text(text.as_bytes()), Ok(wanted));
    }

    #[test]
    fn a_bad_file_names_its_line_and_why() {
        let twice = Problem::Twice {
            name: "a".into(),
            first: 1,
        };
        for (bytes, line, problem) in [
            (&b""[..], 0, Problem::Blank),
            (b"\xef\xbb\xbf\r\n \r\n", 0, Problem::Blank),
            (b"a = b\nhalf", 2, Problem::NoEquals),
            (b"= half", 1, Problem::NoName),
            (b":) x", 1, Problem::NoEquals),
            (b":vn", 1, Problem::NoEquals),
            (b"a = ", 1, Problem::NoText),
            (b"a b = c", 1, Problem::Space),
            (b"a:b\n#\n a = c", 3, twice),
            (b"a:b\nc:\xff", 2, Problem::NotUtf8),
        ] {
            let wanted = Err(BadLine { line, problem });
            assert_eq!(from_text(bytes), wanted, "{bytes:?}");
        }
    }

    #[test]
    fn writing_again_keeps_what_the_user_wrote() {
        let old = "# của tôi\n\n  vn : Việt Nam\ngone:x\n# giữa\nko = không\nlast=1";
        let now = table(&[
            ("vn", "Việt Nam"),
            ("ko", "khong"),
            ("last", "1"),
            ("new", "2"),
        ]);
        let text = to_text(&now, "Chú thích", old);
        assert_eq!(
            text,
            "\u{feff}# của tôi\n\n  vn : Việt Nam\n# giữa\nko = khong\nlast=1\r\nnew = 2\r\n"
        );
        assert_eq!(to_text(&now, "Chú thích", &text), text);
        let emptied = to_text(&Table::new(), "Chú thích", "a = 1\n\nb:2\n");
        assert_eq!(emptied, "\u{feff}# Chú thích\r\n\r\n");
    }

    /// Like the top of a new file: comments and samples that hold both separators.
    const HEADER: &str = "BẢNG GÕ TẮT CỦA PHINKEY\n\n\
        Mỗi dòng là một từ gõ tắt:  từ viết tắt = nội dung\n\
        Sửa xong, lưu tệp (Ctrl+S) là dùng được ngay.\n\n\
        Vài ví dụ. Xoá dấu # ở đầu dòng để dùng:\nvn = Việt Nam\nsdt = 0900 000 000\n\
        :smile: = 🙂\nkt = Kính thư,\\nNguyễn Văn A\n\n\
        Muốn xuống dòng trong nội dung, viết \\n như ví dụ cuối.\n\
        Dòng có dấu # ở đầu thì PhinKey bỏ qua.";

    #[test]
    fn our_own_file_is_imported() {
        let hard = table(&[
            ("#tag", "a = b"),
            (":smile:", "🙂"),
            ("a=b", "  spaced "),
            ("dir", "C:\\new\\"),
            ("two", "one\ntwo"),
            ("url", "http://a.b"),
        ]);
        for header in [HEADER, ""] {
            assert_eq!(parse_file(&to_text(&hard, header, "")), hard);
        }
        let pasted = to_text(&Table::new(), HEADER, "")
            + ";DO NOT DELETE THIS LINE*** version=1 ***\r\nvn:Việt Nam\r\nhalf\r\n";
        assert_eq!(parse_file(&pasted), table(&[("vn", "Việt Nam")]));
    }

    #[test]
    fn a_hand_written_file_is_imported() {
        let wanted = table(&[("vn", "Việt Nam"), ("ko", "không")]);
        for text in [
            "vn=Việt Nam\nko=không",
            "#ghi chú\nvn=Việt Nam\nko = không",
            "vn:Việt Nam\nko = không\n",
        ] {
            assert_eq!(parse_file(text), wanted, "{text:?}");
        }
    }

    #[test]
    fn a_list_of_unikey_or_evkey_is_literal() {
        let unikey =
            "\u{feff};DO NOT DELETE THIS LINE*** version=1 ***\neq:a = b\ndir:C:\\new\n#t:x\n";
        let wanted = table(&[("eq", "a = b"), ("dir", "C:\\new"), ("#t", "x")]);
        assert_eq!(parse_file(unikey), wanted);
        let evkey = "Không được xoá dòng này<<<version=3>>>\neq||a = b\n#t||C:\\new\n";
        let wanted = table(&[("eq", "a = b"), ("#t", "C:\\new")]);
        assert_eq!(parse_file(evkey), wanted);
        let bare = "eq||a = b\n#t||C:\\new\n";
        assert_eq!(parse_file(bare), wanted);
    }

    #[test]
    fn a_line_added_to_a_list_by_hand_is_read_as_ours() {
        let text = ";DO NOT DELETE THIS LINE*** version=1 ***\nvn:Việt Nam\n\
                    ko = không\nweb = https://a.vn\n:smile: = 🙂\n# off:x\n#off = x\nhalf\n";
        let wanted = table(&[
            ("vn", "Việt Nam"),
            ("ko", "không"),
            ("web", "https://a.vn"),
            (":smile:", "🙂"),
        ]);
        assert_eq!(parse_file(text), wanted);
    }
}
