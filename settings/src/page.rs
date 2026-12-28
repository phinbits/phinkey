//! The window: its tabs, and what VNKey has to say above them.

use rune::{Cx, El, col, row, text};

use crate::look::{APART, CORNER, INSET, Look, body};
use crate::parts::tabs;
use crate::state::{State, Tab};
use crate::{system, typing};

pub const WIDTH: f32 = 560.0;

pub fn view(state: &State, cx: &mut Cx<State>) -> El {
    let look = &Look::new(cx.system_dark());
    let page = match state.tab {
        Tab::Typing => typing::page(state, look),
        Tab::System => system::page(state, look),
    };
    col()
        .w_full()
        .padding(APART)
        .gap(APART)
        .fill(look.page)
        .child(tabs(state.tab, look))
        .children(notice(state, look))
        .children(page)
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
