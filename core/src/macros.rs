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
