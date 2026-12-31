//! A Core Foundation message port, the same one the Swift settings window uses.

use std::ffi::c_void;
use std::ptr::{null, null_mut};
use std::sync::{Mutex, PoisonError};

use serde_json::{Value, json};

const PORT: &str = "com.phinbits.phinkey.settings";
const UTF8: u32 = 0x0800_0100;
const SEND_SECONDS: f64 = 2.0;
const REPLY_SECONDS: f64 = 5.0;

/// macOS gives every thread the same port, and a port answers one question at a time.
static ASKING: Mutex<()> = Mutex::new(());

type Ref = *const c_void;

#[link(name = "CoreFoundation", kind = "framework")]
unsafe extern "C" {
    static kCFRunLoopDefaultMode: Ref;
    fn CFStringCreateWithBytes(
        allocator: Ref,
        bytes: *const u8,
        length: isize,
        encoding: u32,
        external: u8,
    ) -> Ref;
    fn CFDataCreate(allocator: Ref, bytes: *const u8, length: isize) -> Ref;
    fn CFDataGetBytePtr(data: Ref) -> *const u8;
    fn CFDataGetLength(data: Ref) -> isize;
    fn CFMessagePortCreateRemote(allocator: Ref, name: Ref) -> Ref;
    fn CFMessagePortSendRequest(
        port: Ref,
        id: i32,
        data: Ref,
        send_timeout: f64,
        reply_timeout: f64,
        reply_mode: Ref,
        reply: *mut Ref,
    ) -> i32;
    fn CFRelease(object: Ref);
}

/// Releases what a "Create" function returned.
struct Owned(Ref);

impl Owned {
    fn new(object: Ref) -> Option<Owned> {
        // Not `then_some`, which would make one from null too and release it.
        (!object.is_null()).then(|| Owned(object))
    }
}

impl Drop for Owned {
    fn drop(&mut self) {
        // SAFETY: never null, and owned by this value alone.
        unsafe { CFRelease(self.0) }
    }
}

pub fn ask(command: &str, path: &[&str], value: &Value) -> Result<Vec<u8>, String> {
    let _turn = ASKING.lock().unwrap_or_else(PoisonError::into_inner);
    let message = json!({"command": command, "path": path, "value": value}).to_string();
    // SAFETY: the pointers and lengths describe live strings, and every object made is checked and owned.
    unsafe {
        let name = Owned::new(CFStringCreateWithBytes(
            null(),
            PORT.as_ptr(),
            PORT.len() as isize,
            UTF8,
            0,
        ));
        let data = Owned::new(CFDataCreate(
            null(),
            message.as_ptr(),
            message.len() as isize,
        ));
        let (Some(name), Some(data)) = (name, data) else {
            return Err("Không đủ bộ nhớ.".into());
        };
        let port = Owned::new(CFMessagePortCreateRemote(null(), name.0));
        let port = port.ok_or("PhinKey chưa chạy. Hãy mở lại PhinKey.")?;
        let mut reply: Ref = null_mut();
        let status = CFMessagePortSendRequest(
            port.0,
            0,
            data.0,
            SEND_SECONDS,
            REPLY_SECONDS,
            kCFRunLoopDefaultMode,
            &mut reply,
        );
        let reply = Owned::new(reply).filter(|_| status == 0);
        let reply = reply.ok_or_else(|| format!("PhinKey không trả lời (mã {status})."))?;
        let length = CFDataGetLength(reply.0) as usize;
        if length == 0 {
            return Ok(Vec::new());
        }
        Ok(std::slice::from_raw_parts(CFDataGetBytePtr(reply.0), length).to_vec())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn nothing_is_not_owned() {
        assert!(Owned::new(null()).is_none());
    }
}
