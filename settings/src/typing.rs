//! The Gõ tab: how typing works, and a place to try it.

use rune::{El, text_input};
use serde_json::json;

use crate::controls::segments;
use crate::look::{CORNER, INSET, Look, body};
use crate::parts::{Check, columns, group, section, stacked, thirds};
use crate::shortcut;
use crate::shortcut_field::{ShortcutField, switch_shortcuts};
use crate::state::State;

const METHODS: &[(&str, &str)] = &[("VNI", "vni"), ("Telex", "telex")];

pub fn page(state: &State, look: &Look) -> Vec<El> {
    let mut page = vec![
        method(state, look),
        columns(typing(state, look), spelling(state, look)),
    ];
    if state.uses_telex() {
        page.push(telex(state, look));
    }
    page.push(sample(state, look));
    page
}

/// What people change most, in one row.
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
    let switch_help = format!(
        "Bấm vào biểu tượng trên {} cũng chuyển được.",
        state.platform.bar()
    );
    let undo = ShortcutField {
        setting: "undo_hotkey",
        name: "Khôi phục từ đang gõ",
        allows_escape: true,
    };
    let undo_help = format!(
        "Trả lại các phím đã gõ. Chỉ dùng riêng một phím như {} cũng được.",
        shortcut::label("ctrl", state.platform)
    );
    let parts = [
        stacked("Kiểu gõ", "", method.w_full(), look),
        stacked(
            "Chuyển Việt – Anh",
            &switch_help,
            switch_shortcuts(state, look),
            look,
        ),
        stacked(
            "Khôi phục từ đang gõ",
            &undo_help,
            undo.build(state, look),
            look,
        ),
    ];
    group([thirds(parts)], look)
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
        Check::new("modern_tone", "Đặt dấu kiểu hoà, thuý").help("Bỏ chọn thì ra hòa, thúy."),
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
    let foreign = Check::new("foreign_initials", "Cho phép dzô, krông, fá");
    rows.push(
        foreign
            .help("Cả các từ bắt đầu bằng br, cl, j, w, z và các phụ âm ngoại lai khác.")
            .under(1, is_on),
    );
    let rows = rows.into_iter().map(|row| row.build(state, look));
    section("Chính tả", group(rows, look), look)
}

fn telex(state: &State, look: &Look) -> El {
    let w = Check::new("telex_w", "Phím w ra ư").build(state, look);
    let brackets = Check::new("telex_brackets", "Phím [ và ] ra ơ và ư").build(state, look);
    section("Telex", group([columns(w, brackets)], look), look)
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
        .h(30.0)
        .px(INSET)
        .py(6.0)
        .radius(CORNER)
        .fill(look.group)
        .border(1.0, look.control_edge)
        .on_edit(|state: &mut State| &mut state.sample);
    section("Gõ thử", field, look)
}
