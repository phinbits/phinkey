//! VNKey's settings window, drawn by Rune on macOS and Windows. It shows and changes the settings of the
//! running VNKey, which owns the file.
//!
//! On macOS a program of its own (`main.rs`). On Windows a static library inside `VNKeyGUI.exe`,
//! together with the typing core, so that both Rust parts share one standard library.
mod agent;
mod app_rule;
mod apps;
#[cfg(windows)]
mod center_windows;
mod controls;
mod files;
mod icon_editor;
mod icon_view;
mod icons;
mod look;
mod macro_list;
mod macros;
mod page;
mod parts;
mod picture;
mod platform;
mod preset_tile;
mod shortcut;
mod shortcut_field;
mod state;
mod system;
mod typing;
#[cfg(test)]
mod window_tests;

use std::time::Duration;

use rune::{App, AppHandle, AppSpec, CpuFirst, WindowOptions};

use platform::Platform;
use state::State;

const REFRESH: Duration = Duration::from_secs(1);
/// Its number in `windows/src/vkey.rc`.
#[cfg(windows)]
const APP_ICON: u16 = 1;

/// The C interface of the typing core, which `VNKeyGUI.exe` links from this library.
#[cfg(windows)]
pub use vkey_core::ffi;

/// Runs the window until it is closed. `VNKeyGUI.exe` calls this.
#[cfg(windows)]
#[unsafe(no_mangle)]
pub extern "C" fn vnkey_settings_run() {
    run();
}

pub fn run() {
    #[cfg(windows)]
    rune::set_app_icon_resource(APP_ICON);
    let app = App::new(spec());
    // VNKey chooses the screen on Windows: see `settings_window.cpp`.
    #[cfg(windows)]
    let app = {
        center_windows::start();
        app.centered()
    };
    let handle = app.handle();
    app.window_options(WindowOptions::default().resizable(false))
        .fit_content_height()
        .modifier_keys()
        .on_key_capture(State::on_key)
        .on_key_up_capture(State::on_key_up)
        // A still window: the GPU renderer would only take memory.
        .cpu_first(CpuFirst::Only)
        .on_focus(State::on_focus)
        .on_ready(move |_| {
            #[cfg(windows)]
            center_windows::stop();
            follow(handle.clone());
        })
        .run();
}

fn spec() -> AppSpec<State> {
    AppSpec::<State> {
        min_size: Some((page::WIDTH, 1.0)),
        families: ("system-ui", "ui-monospace"),
        // To look at the Windows version on a Mac, and the other way round.
        scenes: &[
            ("mac", |s| s.platform = Platform::Mac),
            ("windows", State::show_windows),
            ("recording", |s| s.recorder.start("switch_hotkey", false)),
            ("telex", State::show_telex),
            ("system", |s| s.show(state::Tab::System)),
            ("macros", |s| {
                s.show(state::Tab::Macros);
                macros::show_editor(s);
            }),
            ("apps", |s| {
                s.show(state::Tab::Apps);
                apps::show_sample(s);
            }),
            ("icon", |s| {
                s.show(state::Tab::System);
                icon_editor::show_open(s);
            }),
            ("welcome", |s| {
                (s.is_first_start, s.is_trusted) = (true, false);
                s.problem = "VNKey cần quyền Trợ năng (Accessibility) để gõ tiếng Việt".into();
            }),
            ("problem", |s| {
                s.problem = "VNKey chưa chạy. Hãy mở lại VNKey.".into()
            }),
        ],
        ..AppSpec::new(
            "Cài đặt VNKey",
            (page::WIDTH, 560.0),
            State::new,
            page::view,
        )
    }
}

/// The menu and typing change settings too.
fn follow(handle: AppHandle<State>) {
    if rune::is_headless() {
        return;
    }
    std::thread::spawn(move || {
        loop {
            let read = agent::read();
            // Asked for again while minimised.
            if read.as_ref().is_ok_and(|read| read.wanted_tab.is_some()) {
                handle.focus();
            }
            handle.update_if(move |state, _| state.follow(read));
            std::thread::sleep(REFRESH);
        }
    });
}
