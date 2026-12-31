//! The Hệ thống tab: what is set once.

use rune::{El, FileDialogOptions, Tx, row};
use serde_json::{Value, json};

use crate::agent;
use crate::controls::{button, segments};
use crate::files;
use crate::icon_editor::LANGUAGES;
use crate::icon_view;
use crate::icons::presets;
use crate::look::{Look, NEAR};
use crate::parts::{Check, columns, control_row, group, section};
use crate::platform::Platform;
use crate::preset_tile::preset_tile;
use crate::state::{State, Waiting};

pub fn page(state: &State, look: &Look) -> Vec<El> {
    vec![options(state, look), icon(state, look), data(state, look)]
}

fn options(state: &State, look: &Look) -> El {
    let start = Check::new("start_at_login", "Khởi động cùng máy").build(state, look);
    let sound = Check::new("switch_sound", "Âm thanh khi chuyển ngôn ngữ").build(state, look);
    let mut rows = vec![columns(start, sound)];
    if state.platform == Platform::Mac {
        let lock = Check::new("lock_badge", "Hiện ổ khoá khi bàn phím bị khoá")
            .help("Ứng dụng khác khoá bàn phím khi bạn nhập mật khẩu. Lúc đó PhinKey không gõ được, dù có hiện ổ khoá hay không.");
        rows.push(lock.build(state, look));
    }
    if state.can_update {
        let updates = Check::new("check_updates", "Tự kiểm tra bản mới")
            .help("Chỉ kiểm tra khi bạn mở menu, nhiều nhất mỗi ngày một lần.");
        rows.push(updates.build(state, look));
    }
    let chosen = if state.is_on("start_vietnamese") {
        "vietnamese"
    } else {
        "english"
    };
    let language = segments(
        "Ngôn ngữ mặc định",
        LANGUAGES,
        chosen,
        look,
        |state, language| {
            state.set("start_vietnamese", json!(language == "vietnamese"));
        },
    );
    let help = "Dùng khi đăng nhập và trong ứng dụng bạn chưa gõ lần nào.";
    rows.push(control_row("Ngôn ngữ mặc định", help, language, look));
    group(rows, look)
}

/// The ready-made icons under their heading: also part of the welcome.
pub fn ready_icons(state: &State, look: &Look) -> El {
    let tiles = presets(state.platform)
        .iter()
        .map(|preset| preset_tile(preset, state, look));
    let tiles = row().w_full().gap(NEAR).children(tiles);
    let heading = format!("Biểu tượng trên {}", state.platform.bar());
    section(&heading, tiles, look)
}

fn icon(state: &State, look: &Look) -> El {
    let editor = state.icon.is_open.then(|| icon_view::view(state, look));
    ready_icons(state, look)
        .gap(NEAR)
        .children(editor)
        .child(icon_view::opener(state, look))
}

fn data(state: &State, look: &Look) -> El {
    let export = button("Xuất…", false, look).on_press(export);
    let import = button("Nhập…", false, look).on_press(import);
    let backup = row().gap(NEAR).child(export).child(import);
    let help = "Giữ lại hoặc mang sang máy khác.";
    let has_log = state.is_on("debug_log") || state.has_log;
    let show = button(
        match state.platform {
            Platform::Mac => "Hiện trong Finder",
            Platform::Windows => "Hiện trong Explorer",
        },
        false,
        look,
    );
    let show = show
        .disabled(!has_log)
        .opacity(if has_log { 1.0 } else { 0.5 })
        .on_press(|state: &mut State| {
            if let Err(problem) = agent::ask("show_log", &Value::Null) {
                state.fail(problem);
            }
        });
    let log = Check::new("debug_log", "Ghi nhật ký để tìm lỗi")
        .help("Không ghi nội dung bạn gõ.")
        .build(state, look);
    let log = row()
        .w_full()
        .pr(12.0)
        .center_y()
        .child(row().grow(1.0).child(log))
        .child(show)
        .h(36.0);
    let rows = [control_row("Cài đặt của PhinKey", help, backup, look), log];
    section("Dữ liệu", group(rows, look), look)
}

fn export(_: &mut State, tx: &mut Tx) {
    let mut options = FileDialogOptions::new().filter("Cài đặt PhinKey", &["json"]);
    options.file_name = Some("Cài đặt PhinKey.json".into());
    tx.save_file(options, |state: &mut State, answer, _| {
        let Some(path) = state.picked(answer) else {
            return;
        };
        match files::write_settings(&path, state.all()) {
            Ok(()) => state.tell("Đã xuất cài đặt."),
            Err(problem) => state.fail(problem),
        }
    });
}

fn import(_: &mut State, tx: &mut Tx) {
    let options = FileDialogOptions::new()
        .message("Chọn tệp cài đặt đã xuất từ PhinKey")
        .filter("Cài đặt PhinKey", &["json"]);
    tx.open_file(options, |state: &mut State, answer, _| {
        let Some(path) = state.picked(answer) else {
            return;
        };
        match files::read_settings(&path) {
            Ok(settings) => state.waiting = Some(Waiting::Import(settings)),
            Err(problem) => state.fail(problem),
        }
    });
}
