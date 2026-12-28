//! The Hệ thống tab: what is set once.

use rune::{El, row};
use serde_json::json;

use crate::icons::presets;
use crate::look::{Look, NEAR};
use crate::parts::{Check, columns, control_row, group, section, segments};
use crate::platform::Platform;
use crate::preset_tile::preset_tile;
use crate::state::State;

const LANGUAGES: &[(&str, &str)] = &[("Tiếng Việt", "vietnamese"), ("Tiếng Anh", "english")];

pub fn page(state: &State, look: &Look) -> Vec<El> {
    vec![options(state, look), icon(state, look)]
}

fn options(state: &State, look: &Look) -> El {
    let start = Check::new("start_at_login", "Khởi động cùng máy").build(state, look);
    let sound = Check::new("switch_sound", "Âm thanh khi chuyển ngôn ngữ").build(state, look);
    let mut rows = vec![columns(start, sound)];
    if state.platform == Platform::Mac {
        let lock = Check::new("lock_badge", "Hiện ổ khoá khi bàn phím bị khoá")
            .help("Ứng dụng khác khoá bàn phím khi bạn nhập mật khẩu. Lúc đó VNKey không gõ được, dù có hiện ổ khoá hay không.");
        rows.push(lock.build(state, look));
    }
    let chosen = if state.is_on("start_vietnamese") {
        "vietnamese"
    } else {
        "english"
    };
    let language = segments(
        "Ngôn ngữ ban đầu",
        LANGUAGES,
        chosen,
        look,
        |state, language| {
            state.set("start_vietnamese", json!(language == "vietnamese"));
        },
    );
    let help = "Dùng khi đăng nhập và trong ứng dụng bạn chưa gõ lần nào.";
    rows.push(control_row("Ngôn ngữ ban đầu", help, language, look));
    group(rows, look)
}

fn icon(state: &State, look: &Look) -> El {
    let tiles = presets(state.platform)
        .iter()
        .map(|preset| preset_tile(preset, state, look));
    let tiles = row().w_full().gap(NEAR).children(tiles);
    section(
        &format!("Biểu tượng trên {}", state.platform.bar()),
        tiles,
        look,
    )
}
