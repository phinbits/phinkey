//! Ends the program when it asks for more memory than it was given. The process that draws a picked
//! picture sets a limit; an SVG of a few kilobytes can ask for gigabytes. It counts what Rust asks
//! for, which is where all of the drawing is, and works the same on macOS and Windows.

use std::alloc::{GlobalAlloc, Layout, System};
use std::sync::atomic::{AtomicIsize, Ordering};

const NO_LIMIT: isize = isize::MAX;

#[global_allocator]
static MEMORY: Counting = Counting;
static LEFT: AtomicIsize = AtomicIsize::new(NO_LIMIT);

/// From now on, at most this many bytes more.
pub fn set(bytes: usize) {
    LEFT.store(bytes as isize, Ordering::Relaxed);
}

struct Counting;

/// Ends the program when `bytes` more are too many. Negative gives back.
fn take(bytes: isize) {
    if LEFT.load(Ordering::Relaxed) == NO_LIMIT {
        return;
    }
    if LEFT.fetch_sub(bytes, Ordering::Relaxed) < bytes {
        std::process::abort();
    }
}

// SAFETY: every call goes on to the system's allocator unchanged.
unsafe impl GlobalAlloc for Counting {
    unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
        take(layout.size() as isize);
        unsafe { System.alloc(layout) }
    }

    unsafe fn alloc_zeroed(&self, layout: Layout) -> *mut u8 {
        take(layout.size() as isize);
        unsafe { System.alloc_zeroed(layout) }
    }

    unsafe fn realloc(&self, pointer: *mut u8, layout: Layout, size: usize) -> *mut u8 {
        take(size as isize - layout.size() as isize);
        unsafe { System.realloc(pointer, layout, size) }
    }

    unsafe fn dealloc(&self, pointer: *mut u8, layout: Layout) {
        take(-(layout.size() as isize));
        unsafe { System.dealloc(pointer, layout) }
    }
}

#[cfg(test)]
mod tests {
    use std::process::Command;

    const ASKED: &str = "PHINKEY_TEST_ASKS_TOO_MUCH";

    /// The limit holds for a whole process, so this test starts itself again to set one.
    #[test]
    fn asking_for_more_than_the_limit_ends_the_program() {
        if std::env::var_os(ASKED).is_some() {
            super::set(32 << 20);
            std::hint::black_box(vec![0u8; 64 << 20]);
            return;
        }
        let name = "memory_limit::tests::asking_for_more_than_the_limit_ends_the_program";
        let again = Command::new(std::env::current_exe().unwrap())
            .args([name, "--exact"])
            .env(ASKED, "1")
            .output()
            .unwrap();
        assert!(!again.status.success());
    }
}
