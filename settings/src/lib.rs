//! PhinKey's settings window, drawn by Rune on macOS and Windows. It shows and changes the settings of the
//! running PhinKey, which owns the file.
//!
//! On macOS a program of its own (`main.rs`). On Windows a static library inside `PhinKey.exe`,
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
mod memory_limit;
mod own_picture;
mod page;
mod parts;
mod picture;
mod picture_child;
mod picture_drawing;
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
/// The typing tab with its title bar, to centre by before the content has been measured.
#[cfg(target_os = "macos")]
const TYPICAL_HEIGHT: f64 = 430.0;
/// The same for the first start, which also has the welcome, the permission notice and the icons.
#[cfg(target_os = "macos")]
const WELCOME_HEIGHT: f64 = 690.0;
/// Its number in `windows/src/vkey.rc`.
#[cfg(windows)]
const APP_ICON: u16 = 1;

/// The C interface of the typing core, which `PhinKey.exe` links from this library.
#[cfg(windows)]
pub use vkey_core::ffi;

/// Runs the window until it is closed. `PhinKey.exe` calls this.
#[cfg(windows)]
#[unsafe(no_mangle)]
pub extern "C" fn phinkey_settings_run() {
    run();
}

pub fn run() {
    if let Some(code) = picture_child::serve() {
        std::process::exit(code);
    }
    #[cfg(windows)]
    rune::set_app_icon_resource(APP_ICON);
    let app = App::new(spec());
    // PhinKey chooses the screen on Windows: see `settings_window.cpp`.
    #[cfg(windows)]
    let app = {
        center_windows::start();
        app.centered().wheel_glide(false)
    };
    // PhinKey chooses the screen on macOS too, and passes its visible area.
    #[cfg(target_os = "macos")]
    let app = match std::env::args().find_map(|argument| screen_area(&argument)) {
        Some(area) => {
            let is_welcome = std::env::args().any(|argument| argument == "--welcome");
            let tall = if is_welcome {
                WELCOME_HEIGHT
            } else {
                TYPICAL_HEIGHT
            };
            app.logical_position(corner_on(area, tall))
        }
        None => app,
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

/// `--screen=x,y,width,height`, in points from the top left of the main screen.
#[cfg(target_os = "macos")]
fn screen_area(argument: &str) -> Option<[f64; 4]> {
    let parts = argument.strip_prefix("--screen=")?.split(',');
    let numbers: Vec<f64> = parts.map(|part| part.parse().ok()).collect::<Option<_>>()?;
    numbers.try_into().ok()
}

/// Centred as Rune centres, a quarter of the spare height above, but for the height it `will` get:
/// fitting the content keeps the top edge. Rune can only centre on a screen it chose itself, and
/// centring after the window shows would make it jump.
#[cfg(target_os = "macos")]
fn corner_on([x, y, width, height]: [f64; 4], will: f64) -> (f64, f64) {
    let spare = (width - f64::from(page::WIDTH), height - will);
    (x + spare.0 / 2.0, y + (spare.1 / 4.0).max(0.0))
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
                s.problem = "PhinKey cần quyền Trợ năng (Accessibility) để gõ tiếng Việt".into();
            }),
            ("problem", |s| {
                s.problem = "PhinKey chưa chạy. Hãy mở lại PhinKey.".into()
            }),
        ],
        ..AppSpec::new(
            "Cài đặt PhinKey",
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
    // For what takes too long to do on the window's thread.
    let window = handle.clone();
    handle.update(move |state, _| state.icon.window = Some(window));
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

#[cfg(all(test, target_os = "macos"))]
mod screen_tests {
    use super::*;

    #[test]
    fn opens_on_the_screen_it_is_given() {
        let above = screen_area("--screen=-410,-1296,2304,1296").unwrap();
        assert_eq!(corner_on(above, TYPICAL_HEIGHT), (462.0, -1079.5));
        // A screen lower than the window: the title bar stays on it.
        assert_eq!(
            corner_on([0.0, 25.0, 800.0, 400.0], TYPICAL_HEIGHT),
            (120.0, 25.0)
        );
        assert_eq!(screen_area("--screen=1,2,3"), None);
        assert_eq!(screen_area("--welcome"), None);
    }
}
