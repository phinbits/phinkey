//! The list of a release, `update.txt`, which both shells read once they have checked its signature.

/// A list naming a larger file is not one of ours.
const MAX_FILE_SIZE: u64 = 256 << 20;
/// Leaves room for the closing zero in the C interface.
const MAX_VERSION_LEN: usize = 31;

#[derive(Debug, PartialEq)]
pub struct Offer {
    pub version: String,
    pub size: u64,
    /// Lower-case hex.
    pub sha256: String,
}

/// What a list says about `file`: a version higher than the `running` one, or none. Anything that
/// isn't a whole list of PhinKey is an error.
pub fn read(list: &[u8], running: &str, file: &str) -> Result<Option<Offer>, ()> {
    let text = std::str::from_utf8(list).map_err(drop)?;
    let mut lines = text.strip_suffix('\n').ok_or(())?.split('\n');
    if lines.next() != Some("phinbits-update 1") || lines.next() != Some("app phinkey") {
        return Err(());
    }
    let version = lines
        .next()
        .and_then(|l| l.strip_prefix("version "))
        .ok_or(())?;
    let newer = numbers(version)? > numbers(running)?;
    let mut found = None;
    for line in lines {
        let mut parts = line.strip_prefix("file ").ok_or(())?.split(' ');
        let (Some(name), Some(size), Some(sha256), None) =
            (parts.next(), parts.next(), parts.next(), parts.next())
        else {
            return Err(());
        };
        let size = number(size)?;
        let is_hex = |b: u8| b.is_ascii_digit() || (b'a'..=b'f').contains(&b);
        if size == 0 || size > MAX_FILE_SIZE || sha256.len() != 64 || !sha256.bytes().all(is_hex) {
            return Err(());
        }
        if name == file && found.replace((size, sha256)).is_some() {
            return Err(());
        }
    }
    let (size, sha256) = found.ok_or(())?;
    Ok(newer.then(|| Offer {
        version: version.to_owned(),
        size,
        sha256: sha256.to_owned(),
    }))
}

fn number(text: &str) -> Result<u64, ()> {
    if !text.bytes().all(|b| b.is_ascii_digit()) {
        return Err(());
    }
    text.parse().map_err(drop)
}

/// `1.2.3`, compared number by number.
fn numbers(version: &str) -> Result<[u64; 3], ()> {
    if version.len() > MAX_VERSION_LEN {
        return Err(());
    }
    let parts: Vec<u64> = version.split('.').map(number).collect::<Result<_, _>>()?;
    parts.try_into().map_err(drop)
}

#[cfg(test)]
mod tests {
    use super::*;

    const HASH: &str = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

    fn list(app: &str, version: &str) -> String {
        format!(
            "phinbits-update 1\napp {app}\nversion {version}\nfile PhinKey.dmg 12 {HASH}\nfile PhinKey.exe 34 {HASH}\n"
        )
    }

    fn of(list: &str) -> Result<Option<Offer>, ()> {
        read(list.as_bytes(), "0.2.0", "PhinKey.exe")
    }

    #[test]
    fn a_higher_version_is_offered() {
        for version in ["0.2.1", "0.10.0", "1.0.0"] {
            let offer = of(&list("phinkey", version)).unwrap().unwrap();
            assert_eq!((offer.version.as_str(), offer.size), (version, 34));
            assert_eq!(offer.sha256, HASH);
        }
    }

    #[test]
    fn an_older_or_equal_version_is_not() {
        for version in ["0.2.0", "0.1.9", "0.0.0"] {
            assert_eq!(of(&list("phinkey", version)), Ok(None));
        }
    }

    #[test]
    fn anything_else_is_refused() {
        let good = list("phinkey", "0.3.0");
        let bad = [
            list("sysbeat", "0.3.0"),
            list("phinkey", "0.3"),
            list("phinkey", "0.3.0-beta"),
            list("phinkey", "v0.3.0"),
            list("phinkey", "0.+3.0"),
            good.replace("update 1", "update 2"),
            good.replace('\n', "\r\n"),
            good.trim_end().to_owned(),
            good.clone() + "\n",
            good.clone() + "more\n",
            good.replace("PhinKey.exe", "Other.exe"),
            good.replace("PhinKey.dmg", "PhinKey.exe"),
            good.replace(" 34 ", " 0 "),
            good.replace(" 34 ", " 999999999999 "),
            good.replace(" 34 ", " -1 "),
            good.replace("cdef\n", "cde\n"),
            good.replace("abcdef", "ABCDEF"),
            String::new(),
        ];
        for list in bad {
            assert_eq!(of(&list), Err(()), "{list:?}");
        }
        assert_eq!(read(&[0xff, b'\n'], "0.2.0", "PhinKey.exe"), Err(()));
    }
}
