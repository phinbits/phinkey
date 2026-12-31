//! WM_COPYDATA to PhinKey's hidden window, which answers the same way before the call returns.

use std::cell::RefCell;
use std::ptr::{null, null_mut};

use serde_json::Value;
use windows_sys::Win32::Foundation::{HWND, LPARAM, LRESULT, WPARAM};
use windows_sys::Win32::System::DataExchange::COPYDATASTRUCT;
use windows_sys::Win32::System::LibraryLoader::GetModuleHandleW;
use windows_sys::Win32::UI::WindowsAndMessaging::{
    CreateWindowExW, DefWindowProcW, DestroyWindow, FindWindowW, HWND_MESSAGE, RegisterClassW,
    SMTO_ABORTIFHUNG, SendMessageTimeoutW, WM_COPYDATA, WNDCLASSW,
};

/// Both ends use these: see `settings_port.h`.
const AGENT_CLASS: &str = "VKeyMainWindow";
const REQUEST: usize = 0x564B_5301;
const REPLY: usize = 0x564B_5302;
const TIMEOUT_MS: u32 = 5000;

thread_local! {
    static ANSWER: RefCell<Option<Vec<u8>>> = const { RefCell::new(None) };
}

fn wide(text: &str) -> Vec<u16> {
    text.encode_utf16().chain([0]).collect()
}

unsafe extern "system" fn on_message(
    window: HWND,
    message: u32,
    wide: WPARAM,
    data: LPARAM,
) -> LRESULT {
    if message != WM_COPYDATA {
        // SAFETY: passes on what Windows gave.
        return unsafe { DefWindowProcW(window, message, wide, data) };
    }
    // SAFETY: with this message Windows passes a structure that lives until we return.
    let copy = unsafe { &*(data as *const COPYDATASTRUCT) };
    if copy.dwData != REPLY || copy.lpData.is_null() {
        return 0;
    }
    // SAFETY: Windows copied this many bytes into our process.
    let bytes =
        unsafe { std::slice::from_raw_parts(copy.lpData.cast::<u8>(), copy.cbData as usize) };
    ANSWER.set(Some(bytes.to_vec()));
    1
}

/// Receives the answer. It belongs to the thread that asks, and lives for one question.
struct Mailbox(HWND);

impl Mailbox {
    fn new() -> Option<Mailbox> {
        let name = wide("VKeySettingsMailbox");
        // SAFETY: all strings end in a zero and outlive the calls. Registering twice only fails.
        let window = unsafe {
            let module = GetModuleHandleW(null());
            let class = WNDCLASSW {
                lpfnWndProc: Some(on_message),
                hInstance: module,
                lpszClassName: name.as_ptr(),
                ..std::mem::zeroed()
            };
            RegisterClassW(&class);
            CreateWindowExW(
                0,
                name.as_ptr(),
                null(),
                0,
                0,
                0,
                0,
                0,
                HWND_MESSAGE,
                null_mut(),
                module,
                null(),
            )
        };
        (!window.is_null()).then_some(Mailbox(window))
    }
}

impl Drop for Mailbox {
    fn drop(&mut self) {
        // SAFETY: made by this thread and not destroyed yet.
        unsafe { DestroyWindow(self.0) };
    }
}

pub fn ask(command: &str, path: &[&str], value: &Value) -> Result<Vec<u8>, String> {
    // Three lines: JSON never holds a line break of its own.
    let message = format!("{command}\n{}\n{value}", Value::from(path));
    let mailbox = Mailbox::new().ok_or("Windows không tạo được cửa sổ để hỏi PhinKey.")?;
    let copy = COPYDATASTRUCT {
        dwData: REQUEST,
        cbData: message.len() as u32,
        lpData: message.as_ptr().cast_mut().cast(),
    };
    ANSWER.set(None);
    let class = wide(AGENT_CLASS);
    // SAFETY: the structure and the text it points to live until the call returns.
    unsafe {
        let agent = FindWindowW(class.as_ptr(), null());
        if agent.is_null() {
            return Err("PhinKey chưa chạy. Hãy mở lại PhinKey.".into());
        }
        SendMessageTimeoutW(
            agent,
            WM_COPYDATA,
            mailbox.0 as WPARAM,
            &raw const copy as LPARAM,
            SMTO_ABORTIFHUNG,
            TIMEOUT_MS,
            null_mut(),
        );
    }
    ANSWER.take().ok_or_else(|| "PhinKey không trả lời.".into())
}
