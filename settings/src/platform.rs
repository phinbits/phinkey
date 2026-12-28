/// What differs between the two systems on this page. A value and not a `cfg`, so that each can be
/// drawn and tested on the other.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Platform {
    Mac,
    Windows,
}

impl Platform {
    /// Where the icon is.
    pub fn bar(self) -> &'static str {
        match self {
            Platform::Mac => "thanh menu",
            Platform::Windows => "thanh tác vụ",
        }
    }

    pub const fn current() -> Platform {
        if cfg!(target_os = "macos") {
            Platform::Mac
        } else {
            Platform::Windows
        }
    }
}
