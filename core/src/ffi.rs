//! The C interface declared in `include/vkey.h`. Handles are not thread-safe: the shell locks.

use crate::controller::{Controller, Key, Outcome};
use crate::macros;
use crate::settings::{self, Output};
use crate::update;
use serde_json::{Value, json};
use std::ffi::{CStr, CString, c_char};
use std::path::{Path, PathBuf};

pub struct Handle {
    controller: Controller,
    /// Backs `VkResult::text` until the next one.
    text: Vec<u16>,
}

impl Handle {
    fn result(&mut self, outcome: Outcome) -> VkResult {
        let has_edit = outcome.edit.is_some();
        let edit = outcome.edit.unwrap_or_default();
        self.text.clear();
        self.text.extend(edit.text.encode_utf16());
        VkResult {
            text: self.text.as_ptr(),
            text_len: self.text.len() as u32,
            backspaces: edit.backspaces as u32,
            has_edit,
            consumed: outcome.consumed,
            switched: outcome.switched,
        }
    }
}

#[repr(C)]
pub struct VkResult {
    pub text: *const u16,
    pub text_len: u32,
    pub backspaces: u32,
    pub has_edit: bool,
    pub consumed: bool,
    pub switched: bool,
}

#[repr(C)]
pub struct VkOutput {
    /// 0 Backspace, 1 guard, 2 select.
    pub method: u32,
    pub delay_ms: u32,
}

const KEY_CHAR: u32 = 0;
const KEY_BACKSPACE: u32 = 1;

/// # Safety
/// Every pointer argument in this file must be null or a valid NUL-terminated UTF-8 string.
unsafe fn text<'a>(pointer: *const c_char) -> Result<&'a str, String> {
    if pointer.is_null() {
        return Ok("");
    }
    unsafe { CStr::from_ptr(pointer) }
        .to_str()
        .map_err(|e| e.to_string())
}

fn give(text: String) -> *mut c_char {
    CString::new(text.replace('\0', "")).map_or(std::ptr::null_mut(), CString::into_raw)
}

fn give_error(result: Result<(), String>) -> *mut c_char {
    result.map_or_else(give, |()| std::ptr::null_mut())
}

/// # Safety
/// `problem` must be null or writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_open(path: *const c_char, problem: *mut *mut c_char) -> *mut Handle {
    let (controller, found) =
        Controller::open(PathBuf::from(unsafe { text(path) }.unwrap_or_default()));
    if !problem.is_null() {
        unsafe { *problem = found.map_or(std::ptr::null_mut(), give) };
    }
    Box::into_raw(Box::new(Handle {
        controller,
        text: Vec::new(),
    }))
}

/// # Safety
/// `handle` must come from `vk_open` and not be used again.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_close(handle: *mut Handle) {
    drop(unsafe { Box::from_raw(handle) });
}

/// # Safety
/// `string` must be null or come from this library, and not be used again.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_free(string: *mut c_char) {
    if !string.is_null() {
        drop(unsafe { CString::from_raw(string) });
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn vk_key(handle: &mut Handle, kind: u32, ch: u32, mods: u32) -> VkResult {
    let key = match (kind, char::from_u32(ch)) {
        (KEY_CHAR, Some(ch)) => Key::Char(ch),
        (KEY_BACKSPACE, _) => Key::Backspace,
        _ => Key::Jump,
    };
    let outcome = handle.controller.key(key, mods);
    handle.result(outcome)
}

#[unsafe(no_mangle)]
pub extern "C" fn vk_modifiers(handle: &mut Handle, mods: u32) -> VkResult {
    let outcome = handle.controller.modifiers(mods);
    handle.result(outcome)
}

#[unsafe(no_mangle)]
pub extern "C" fn vk_jump(handle: &mut Handle) {
    handle.controller.jump();
}

/// # Safety
/// See `text`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_app(handle: &mut Handle, id: *const c_char, is_browser: bool) -> bool {
    handle
        .controller
        .switch_app(unsafe { text(id) }.unwrap_or_default(), is_browser)
}

#[unsafe(no_mangle)]
pub extern "C" fn vk_output(handle: &Handle) -> VkOutput {
    let (output, delay_ms) = handle.controller.output();
    let method = match output {
        Output::Auto | Output::Backspace => 0,
        Output::Guard => 1,
        Output::Select => 2,
    };
    VkOutput { method, delay_ms }
}

#[unsafe(no_mangle)]
pub extern "C" fn vk_vietnamese(handle: &Handle) -> bool {
    handle.controller.vietnamese()
}

#[unsafe(no_mangle)]
pub extern "C" fn vk_set_vietnamese(handle: &mut Handle, vietnamese: bool) {
    handle.controller.set_vietnamese(vietnamese);
}

/// # Safety
/// See `text`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_get(handle: &Handle, path: *const c_char) -> *mut c_char {
    let value = unsafe { text(path) }.and_then(parse_path).and_then(|keys| {
        handle
            .controller
            .settings()
            .get(&as_strs(&keys))
            .ok_or_else(String::new)
    });
    value.map_or(std::ptr::null_mut(), |v| give(v.to_string()))
}

/// # Safety
/// See `text`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_set(
    handle: &mut Handle,
    path: *const c_char,
    value: *const c_char,
) -> *mut c_char {
    let result = unsafe { text(path) }.and_then(parse_path).and_then(|keys| {
        let value: Value =
            serde_json::from_str(unsafe { text(value) }?).map_err(|e| e.to_string())?;
        handle.controller.set(&as_strs(&keys), value)
    });
    give_error(result)
}

/// Replaces every setting with an exported file's. `*skipped` says that some of it is from a newer
/// version and was left out.
///
/// # Safety
/// `skipped` must be writable. See `text` for the rest.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_import_settings(
    handle: &mut Handle,
    content: *const c_char,
    skipped: *mut bool,
) -> *mut c_char {
    let result =
        unsafe { text(content) }.and_then(|content| handle.controller.import_settings(content));
    unsafe { *skipped = matches!(result, Ok(true)) };
    give_error(result.map(drop))
}

/// How `vk_open` found the settings file: one of the `VK_OPENED_` numbers.
#[unsafe(no_mangle)]
pub extern "C" fn vk_opened(handle: &Handle) -> u32 {
    handle.controller.opened() as u32
}

/// The macro table as a file to edit by hand, under `header` as comments.
///
/// # Safety
/// See `text`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_macros_text(handle: &Handle, header: *const c_char) -> *mut c_char {
    let header = unsafe { text(header) }.unwrap_or_default();
    give(macros::to_text(
        &handle.controller.settings().macros,
        header,
    ))
}

/// Replaces the macro table with what such a file holds, or adds that to it with `keep`.
///
/// # Safety
/// `content` must point to `len` bytes, and `bad_line` must be writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_load_macros(
    handle: &mut Handle,
    content: *const u8,
    len: usize,
    keep: bool,
    bad_line: *mut u32,
) -> bool {
    let content = unsafe { std::slice::from_raw_parts(content, len) };
    let loaded = macros::from_text(content).and_then(|file| {
        let mut table = if keep {
            handle.controller.settings().macros.clone()
        } else {
            macros::Table::new()
        };
        table.extend(file);
        handle
            .controller
            .set(&["macros"], json!(table))
            .map_err(|_| 0)
    });
    unsafe { *bad_line = loaded.err().unwrap_or(0) };
    loaded.is_ok()
}

/// # Safety
/// See `text`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_import_macros(handle: &mut Handle, content: *const c_char) -> u32 {
    handle
        .controller
        .import_macros(unsafe { text(content) }.unwrap_or_default()) as u32
}

#[unsafe(no_mangle)]
pub extern "C" fn vk_take_unsaved(handle: &mut Handle) -> *mut c_char {
    let unsaved = handle.controller.take_unsaved();
    unsaved.map_or(std::ptr::null_mut(), give)
}

/// # Safety
/// See `text`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_write(path: *const c_char, content: *const c_char) -> *mut c_char {
    let texts = unsafe { text(path).and_then(|path| Ok((path, text(content)?))) };
    give_error(texts.and_then(|(path, content)| settings::write_file(Path::new(path), content)))
}

#[repr(C)]
pub struct VkUpdate {
    /// 0 not a list of ours, 1 nothing newer, 2 a newer version.
    pub status: u32,
    pub size: u64,
    pub version: [u8; 32],
    pub sha256: [u8; 65],
}

/// Reads `update.txt`, after its signature was checked.
///
/// # Safety
/// `list` must point to `len` bytes. See `text` for the rest.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vk_read_update(
    list: *const u8,
    len: usize,
    running: *const c_char,
    file: *const c_char,
) -> VkUpdate {
    let list = unsafe { std::slice::from_raw_parts(list, len) };
    let mut result = VkUpdate {
        status: 0,
        size: 0,
        version: [0; 32],
        sha256: [0; 65],
    };
    let names = unsafe { text(running).and_then(|running| Ok((running, text(file)?))) };
    let read = names
        .ok()
        .map(|(running, file)| update::read(list, running, file));
    match read {
        Some(Ok(Some(offer))) => {
            result.status = 2;
            result.size = offer.size;
            // Both fit: `update::read` limits their lengths.
            result.version[..offer.version.len()].copy_from_slice(offer.version.as_bytes());
            result.sha256[..offer.sha256.len()].copy_from_slice(offer.sha256.as_bytes());
        }
        Some(Ok(None)) => result.status = 1,
        _ => {}
    }
    result
}

/// A path is a JSON array, because macro names may hold any separator.
fn parse_path(path: &str) -> Result<Vec<String>, String> {
    if path.is_empty() {
        return Ok(Vec::new());
    }
    serde_json::from_str(path).map_err(|e| format!("path {}: {e}", json!(path)))
}

fn as_strs(keys: &[String]) -> Vec<&str> {
    keys.iter().map(String::as_str).collect()
}
