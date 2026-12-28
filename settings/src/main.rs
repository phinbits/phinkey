//! The Gõ and Hệ thống tabs of VNKey's settings, drawn by Rune on macOS and Windows. A trial: it shows and
//! changes the real settings of the running VNKey, which owns the file.
#![cfg_attr(windows, windows_subsystem = "windows")]

mod agent;
mod icons;
mod look;
mod page;
mod parts;
mod platform;
mod preset_tile;
mod shortcut;
mod shortcut_field;
mod state;
mod system;
mod typing;

use std::time::Duration;

use rune::{App, AppHandle, AppSpec, CpuFirst, WindowOptions};

use platform::Platform;
use state::State;

const REFRESH: Duration = Duration::from_secs(1);

fn main() {
    let spec = AppSpec::<State> {
        min_size: Some((page::WIDTH, 1.0)),
        families: ("system-ui", "ui-monospace"),
        // To look at the Windows version on a Mac, and the other way round.
        scenes: &[
            ("mac", |s| s.platform = Platform::Mac),
            ("windows", State::show_windows),
            ("recording", |s| s.recorder.start("switch_hotkey", false)),
            ("telex", State::show_telex),
            ("system", |s| s.show(state::Tab::System)),
            ("problem", |s| {
                s.problem = "VNKey chưa chạy. Hãy mở lại VNKey.".into()
            }),
        ],
        ..AppSpec::new(
            "Cài đặt VNKey (bản thử)",
            (page::WIDTH, 560.0),
            State::new,
            page::view,
        )
    };
    let app = App::new(spec);
    let handle = app.handle();
    app.window_options(WindowOptions::default().resizable(false))
        .fit_content_height()
        .modifier_keys()
        .on_key_capture(State::on_key)
        .on_key_up_capture(State::on_key_up)
        // A still window: the GPU renderer would only take memory.
        .cpu_first(CpuFirst::Only)
        .on_focus(State::on_focus)
        .on_ready(move |_| follow(handle.clone()))
        .run();
}

/// The menu and typing change settings too.
fn follow(handle: AppHandle<State>) {
    std::thread::spawn(move || {
        loop {
            let read = agent::read();
            handle.update_if(move |state, _| state.take(read));
            std::thread::sleep(REFRESH);
        }
    });
}
