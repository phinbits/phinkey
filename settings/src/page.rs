//! The General tab, in the same order as in the native windows.

use rune::{Cx, El, col, row, text, text_input};
use serde_json::json;

use crate::icons::presets;
use crate::look::{APART, CORNER, INSET, Look, NEAR, body};
use crate::parts::{
    Check, columns, control_row, group, preset_tile, section, segments, shortcut_field,
};
use crate::platform::Platform;
use crate::state::State;

pub const WIDTH: f32 = 680.0;
const METHODS: &[(&str, &str)] = &[("VNI", "vni"), ("Telex", "telex")];

pub fn view(state: &State, cx: &mut Cx<State>) -> El {
    let look = &Look::new(cx.system_dark());
    col()
        .w_full()
        .padding(APART)
        .gap(APART)
        .fill(look.page)
        .children(notice(state, look))
        .child(method(state, look))
        .child(columns(typing(state, look), spelling(state, look)))
        .child(system(state, look))
        .child(icon(state, look))
        .child(sample(state, look))
}

fn notice(state: &State, look: &Look) -> Option<El> {
    let colours = look.kit.c.warning;
    let problem = text(state.problem.clone())
        .font(body())
        .color(look.text)
        .wrap();
    let notice = row()
        .w_full()
        .padding(INSET)
        .radius(CORNER)
        .fill(colours.bg)
        .border(1.0, colours.border)
        .child(problem);
    (!state.problem.is_empty()).then_some(notice)
}

fn method(state: &State, look: &Look) -> El {
    let method = segments(
        "Kiểu gõ",
        METHODS,
        state.text("method"),
        look,
        |state, method| {
            state.set("method", json!(method));
        },
    );
    let rows = [
        control_row("Kiểu gõ", "", method, look),
        control_row(
            "Chuyển Việt – Anh",
            &format!("Bấm vào biểu tượng trên {} cũng chuyển được.", bar(state)),
            shortcut_field("switch_hotkey", false, state, look),
            look,
        ),
        control_row(
            "Khôi phục từ đang gõ",
            "Trả lại các phím đã gõ. Chỉ dùng riêng một phím như Ctrl cũng được.",
            shortcut_field("undo_hotkey", true, state, look),
            look,
        ),
    ];
    section("Cách gõ", group(rows, look), look)
}

fn typing(state: &State, look: &Look) -> El {
    let telex = state.text("method") == "telex";
    let (person, word) = if telex {
        ("nguoiwf", "vieetj")
    } else {
        ("nguoi72", "vie6t5")
    };
    let rows = [
        Check::new("free_marking", "Đặt dấu tự do").help(format!("{person} ra người.")),
        Check::new("auto_capital", "Tự viết hoa đầu câu"),
        Check::new("auto_switch", "Tự chuyển sang tiếng Việt").help(format!(
            "Khi gõ {word} mà đang để tiếng Anh, từ vừa gõ được sửa luôn."
        )),
    ];
    section(
        "Khi gõ",
        group(rows.map(|row| row.build(state, look)), look),
        look,
    )
}

/// Everything that needs the spelling check sits under it.
fn spelling(state: &State, look: &Look) -> El {
    let is_on = state.is_on("spell_check");
    let kept = if state.text("method") == "telex" {
        "class"
    } else {
        "mp3, web3"
    };
    let mut rows = vec![
        Check::new("spell_check", "Kiểm tra chính tả").help(format!("{kept} được giữ nguyên.")),
        Check::new("restore_misspelt", "Tự động khôi phục với từ sai")
            .help("Gõ xong một từ không phải tiếng Việt thì trả lại đúng các phím đã gõ.")
            .under(1, is_on),
    ];
    if state.uses_telex() {
        let english = Check::new("restore_english", "Cả từ tiếng Anh hay gặp")
            .help("Với Telex: test, office được giữ nguyên.")
            .under(2, is_on && state.is_on("restore_misspelt"));
        rows.push(english);
    }
    let foreign = Check::new("foreign_initials", "Cho phép phụ âm đầu ngoại lai");
    rows.push(foreign.help("Như dzô, krông, fá.").under(1, is_on));
    let rows = rows.into_iter().map(|row| row.build(state, look));
    section("Chính tả", group(rows, look), look)
}

fn system(state: &State, look: &Look) -> El {
    let mut rows = vec![
        Check::new("start_at_login", "Khởi động cùng máy"),
        Check::new("switch_sound", "Âm thanh khi chuyển ngôn ngữ"),
    ];
    if state.platform == Platform::Mac {
        let lock = Check::new("lock_badge", "Hiện ổ khoá khi bàn phím bị khoá");
        rows.push(lock.help("Ứng dụng khác khoá bàn phím khi bạn nhập mật khẩu. Lúc đó VNKey không gõ được, dù có hiện ổ khoá hay không."));
    }
    let rows = rows.into_iter().map(|row| row.build(state, look));
    section("Hệ thống", group(rows, look), look)
}

fn icon(state: &State, look: &Look) -> El {
    let tiles = presets(state.platform)
        .iter()
        .map(|preset| preset_tile(preset, state, look));
    let tiles = row().w_full().gap(NEAR).children(tiles);
    section(&format!("Biểu tượng trên {}", bar(state)), tiles, look)
}

/// A place to try the settings above without leaving the window.
fn sample(state: &State, look: &Look) -> El {
    let hint = if state.text("method") == "telex" {
        "tieengs vieetj"
    } else {
        "tie6ng1 vie6t5"
    };
    let field = text_input(&state.sample, body())
        .key("sample")
        .label("Gõ thử")
        .placeholder(format!("Ví dụ: {hint}"), look.quiet)
        .color(look.text)
        .w_full()
        .h(40.0)
        .px(INSET)
        .py(10.0)
        .radius(CORNER)
        .fill(look.group)
        .border(1.0, look.control_edge)
        .on_edit(|state: &mut State| &mut state.sample);
    section("Gõ thử", field, look)
}

fn bar(state: &State) -> &'static str {
    if state.platform == Platform::Mac {
        "thanh menu"
    } else {
        "thanh tác vụ"
    }
}
