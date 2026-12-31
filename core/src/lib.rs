//! Vietnamese typing core shared by every platform shell. No operating-system code lives here.

pub mod auto_switch;
pub mod chars;
pub mod controller;
pub mod english;
pub mod ffi;
pub mod hotkey;
pub mod key_sign;
mod lenient;
pub mod macro_file;
pub mod macros;
pub mod method;
pub mod picture;
pub mod settings;
pub mod syllable;
pub mod text;
pub mod update;
pub mod word;
