//! The window: its tabs, and what PhinKey has to say above them.

use rune::{Anim, Cx, El, Spring, col, row, text};
use serde_json::Value;

use crate::agent;
use crate::controls::button;
use crate::look::{APART, CORNER, INSET, Look, NEAR, body};
use crate::parts::tabs;
use crate::platform::Platform;
use crate::shortcut;
use crate::state::{Message, State, Tab, Waiting};
use crate::{apps, macros, system, typing};

pub const WIDTH: f32 = 560.0;

pub fn view(state: &State, cx: &mut Cx<State>) -> El {
    let is_windows = state.platform == Platform::Windows;
    if is_windows {
        cx.reduced_motion(true);
    }
    let look = &Look::new(cx.system_dark(), state.platform);
    let page = match state.tab {
        Tab::Typing => typing::page(state, look),
        Tab::Macros => macros::page(state, look),
        Tab::Apps => apps::page(state, look),
        Tab::System => system::page(state, look),
    };
    let root = col()
        .w_full()
        .padding(APART)
        .gap(APART)
        .fill(look.page)
        .child(tabs(state.tab, look))
        .children(notices(state, look))
        .children(page);
    if is_windows {
        root.instant_changes()
            .motion(Spring::NONE)
            .hover_motion_within(Anim::INSTANT, Anim::INSTANT)
    } else {
        root
    }
}

/// Whatever needs the user first: what stops PhinKey from typing, a question, then news.
fn notices(state: &State, look: &Look) -> Vec<El> {
    let mut notices = Vec::new();
    if state.is_first_start {
        let how = format!(
            "Chào mừng đến với PhinKey. Chọn kiểu gõ rồi gõ thử bên dưới. Nhấn {} hoặc bấm biểu tượng trên {} để chuyển tiếng Việt và tiếng Anh.",
            shortcut::label("ctrl+shift", state.platform),
            state.platform.bar()
        );
        notices.push(notice(&how, false, None, look));
    }
    if !state.problem.is_empty() {
        let ask = || {
            button("Cấp quyền…", true, look).on_press(|state: &mut State| {
                if let Err(problem) = agent::ask("ask_permission", &Value::Null) {
                    state.fail(problem);
                }
            })
        };
        let ask = (!state.is_trusted).then(ask);
        notices.push(notice(&state.problem, true, ask, look));
    }
    // Part of the welcome, under what stops the typing. The Hệ thống tab has them already.
    if state.is_first_start && state.tab != Tab::System {
        notices.push(system::ready_icons(state, look));
    }
    if let Some(Waiting::Import(_)) = &state.waiting {
        let question = "Thay toàn bộ cài đặt hiện tại? Gõ tắt và thiết lập ứng dụng đang có sẽ mất. Hãy xuất ra tệp trước nếu bạn muốn giữ lại.";
        let answers = row()
            .gap(NEAR)
            .child(button("Huỷ", false, look).on_press(|state: &mut State| state.waiting = None))
            .child(button("Thay", true, look).on_press(State::go_on));
        notices.push(notice(question, true, Some(answers), look));
    }
    if let Some(Message { text, is_problem }) = &state.message {
        notices.push(notice(text, *is_problem, None, look));
    }
    notices
}

fn notice(what: &str, is_problem: bool, action: Option<El>, look: &Look) -> El {
    let (fill, edge) = if is_problem {
        (look.kit.c.warning.bg, look.kit.c.warning.border)
    } else {
        (look.group, look.line)
    };
    let what = text(what.to_owned()).font(body()).color(look.text).wrap();
    row()
        .w_full()
        .padding(INSET)
        .gap(INSET)
        .center_y()
        .radius(CORNER)
        .fill(fill)
        .border(1.0, edge)
        .role("status")
        .child(col().grow(1.0).min_w(0.0).flex_basis(0.0).child(what))
        .children(action)
}
