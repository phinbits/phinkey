//! Opens the window in the middle of its screen. Rune's own centring leaves a quarter of the spare
//! height above, as macOS does, so its moves are corrected until the window is ready.

use std::cell::Cell;
use std::ptr::null_mut;

use windows_sys::Win32::Foundation::{HWND, LPARAM, LRESULT, RECT, WPARAM};
use windows_sys::Win32::Graphics::Gdi::{
    GetMonitorInfoW, MONITOR_DEFAULTTONEAREST, MONITORINFO, MonitorFromWindow,
};
use windows_sys::Win32::System::Threading::GetCurrentThreadId;
use windows_sys::Win32::UI::WindowsAndMessaging::{
    CWPSTRUCT, CallNextHookEx, CallWindowProcW, GWL_STYLE, GWLP_WNDPROC, GetWindowLongPtrW,
    GetWindowLongW, GetWindowRect, HC_ACTION, HHOOK, SWP_NOMOVE, SWP_NOSIZE, SetWindowLongPtrW,
    SetWindowsHookExW, UnhookWindowsHookEx, WH_CALLWNDPROC, WINDOWPOS, WM_WINDOWPOSCHANGING,
    WNDPROC, WS_SYSMENU,
};

thread_local! {
    /// Finds the window as Rune makes it. The moves it is told of are copies, so they are
    /// corrected in the window's own procedure instead.
    static HOOK: Cell<HHOOK> = const { Cell::new(null_mut()) };
    /// The window and its own procedure while ours stands before it.
    static WINDOW: Cell<(HWND, isize)> = const { Cell::new((null_mut(), 0)) };
}

/// Call on the thread that makes the window, before it does.
pub fn start() {
    // SAFETY: a hook on this thread only, by a function that lives as long as the program.
    HOOK.set(unsafe {
        SetWindowsHookExW(
            WH_CALLWNDPROC,
            Some(on_message),
            null_mut(),
            GetCurrentThreadId(),
        )
    });
}

/// Call on the same thread once the window is on screen, from when it is the user's to move.
pub fn stop() {
    unhook();
    let (window, own) = WINDOW.get();
    // SAFETY: gives the window back its own procedure, unless another now stands before ours.
    unsafe {
        if !window.is_null() && GetWindowLongPtrW(window, GWLP_WNDPROC) == procedure() {
            SetWindowLongPtrW(window, GWLP_WNDPROC, own);
        }
    }
}

fn unhook() {
    let hook = HOOK.replace(null_mut());
    if !hook.is_null() {
        // SAFETY: our own hook, removed once.
        unsafe { UnhookWindowsHookEx(hook) };
    }
}

fn procedure() -> isize {
    on_window_message as *const () as isize
}

unsafe extern "system" fn on_message(code: i32, wide: WPARAM, long: LPARAM) -> LRESULT {
    if code == HC_ACTION as i32 {
        // SAFETY: with this code Windows gives a CWPSTRUCT.
        let window = unsafe { (*(long as *const CWPSTRUCT)).hwnd };
        if WINDOW.get().0.is_null() && has_close_button(window) {
            // SAFETY: a live window of this thread, and a procedure that passes everything on.
            let own = unsafe { GetWindowLongPtrW(window, GWLP_WNDPROC) };
            WINDOW.set((window, own));
            unsafe { SetWindowLongPtrW(window, GWLP_WNDPROC, procedure()) };
            unhook();
        }
    }
    // SAFETY: passes on what Windows gave.
    unsafe { CallNextHookEx(null_mut(), code, wide, long) }
}

unsafe extern "system" fn on_window_message(
    window: HWND,
    message: u32,
    wide: WPARAM,
    long: LPARAM,
) -> LRESULT {
    if message == WM_WINDOWPOSCHANGING {
        // SAFETY: this message comes with a WINDOWPOS, and what is written there is where the
        // window goes.
        center(unsafe { &mut *(long as *mut WINDOWPOS) });
    }
    // SAFETY: the procedure this window had.
    unsafe {
        let own = std::mem::transmute::<isize, WNDPROC>(WINDOW.get().1);
        CallWindowProcW(own, window, message, wide, long)
    }
}

/// The thread's hidden helper windows have none, though some have the style of a title bar.
fn has_close_button(window: HWND) -> bool {
    // SAFETY: only reads the window.
    let style = unsafe { GetWindowLongW(window, GWL_STYLE) } as u32;
    style & WS_SYSMENU != 0
}

fn center(to: &mut WINDOWPOS) {
    if to.flags & SWP_NOMOVE != 0 {
        return;
    }
    let mut frame = RECT::default();
    let mut screen = MONITORINFO {
        cbSize: size_of::<MONITORINFO>() as u32,
        ..Default::default()
    };
    // SAFETY: each call only reads the window or writes to the struct above.
    let known = unsafe {
        let monitor = MonitorFromWindow(to.hwnd, MONITOR_DEFAULTTONEAREST);
        GetWindowRect(to.hwnd, &mut frame) != 0 && GetMonitorInfoW(monitor, &mut screen) != 0
    };
    if !known {
        return;
    }
    let height = if to.flags & SWP_NOSIZE != 0 {
        frame.bottom - frame.top
    } else {
        to.cy
    };
    let area = screen.rcWork;
    // A window taller than the screen keeps its title bar on it.
    to.y = area.top + ((area.bottom - area.top - height) / 2).max(0);
}
