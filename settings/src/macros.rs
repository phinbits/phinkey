//! The Gõ tắt tab: short names and what they are typed out as.

use std::rc::Rc;

use rune::{
    El, FileDialogOptions, GrowthSpec, ScrollSpec, TextEdit, Tx, col, el, row, spacer, text,
    text_input,
};
use serde_json::{Value, json};

use crate::controls::{CONTROL_CORNER, button, small_button, text_field};
use crate::files;
use crate::look::{INSET, Look, NEAR, body, caption};
use crate::macro_list::{Macro, matching, problem};
use crate::parts::{Check, columns, empty_list, group};
use crate::state::State;

const ROW: f32 = 28.0;
const TALLEST: f32 = 280.0;
const NAME_WIDTH: f32 = 128.0;

#[derive(Default)]
pub struct Macros {
    search: TextEdit,
    draft: Option<Draft>,
    /// The one whose row asks whether to delete it.
    deleting: Option<String>,
}

/// The macro being added or changed.
struct Draft {
    /// The name it has now, empty for a new one.
    original: String,
    name: TextEdit,
    text: TextEdit,
}

pub fn page(state: &State, look: &Look) -> Vec<El> {
    let is_on = state.is_on("macros_enabled");
    let main = Check::new("macros_enabled", "Bật gõ tắt")
        .help("Gõ từ viết tắt rồi gõ dấu cách hoặc dấu câu để ra nội dung đầy đủ.");
    let in_english =
        Check::new("macros_in_english", "Vẫn gõ tắt khi tắt tiếng Việt").under(0, is_on);
    let options = columns(main.build(state, look), in_english.build(state, look));
    let mut page = vec![group([options], look), tools(state, look)];
    page.extend(
        state
            .macros
            .draft
            .as_ref()
            .map(|draft| editor(draft, look).key("macro-editor")),
    );
    page.push(list(state, look).key("macro-list-group"));
    page
}

fn tools(state: &State, look: &Look) -> El {
    let search = text_field(
        &state.macros.search,
        "Tìm gõ tắt",
        "Tìm từ viết tắt hoặc nội dung",
        look,
    )
    .key("macro-search")
    .on_edit(|state: &mut State| &mut state.macros.search);
    let import = button("Nhập từ tệp…", false, look).on_press(pick_file);
    let add = button("Thêm", state.macros.draft.is_none(), look).on_press(
        |state: &mut State, tx: &mut Tx| {
            edit(
                state,
                Macro {
                    key: String::new(),
                    text: String::new(),
                },
                tx,
            )
        },
    );
    row()
        .w_full()
        .gap(NEAR)
        .child(row().grow(1.0).child(search))
        .child(import)
        .child(add)
}

fn list(state: &State, look: &Look) -> El {
    let macros = state.get("macros");
    let rows = Rc::new(matching(macros, &state.macros.search.text));
    if rows.is_empty() {
        let is_new = macros.as_object().is_none_or(|macros| macros.is_empty());
        let reason = if is_new {
            "Chưa có gõ tắt nào. Bấm Thêm, hoặc nhập tệp của EVKey, UniKey hay PhinKey."
        } else {
            "Không tìm thấy."
        };
        return empty_list(reason, look);
    }
    let height = (rows.len() as f32 * ROW).min(TALLEST);
    let (keys, dark, platform) = (rows.clone(), look.dark, state.platform);
    let list = col().w_full().growth(GrowthSpec::default()).virtual_rows(
        rows.len(),
        ROW,
        move |_: &State, i| keys[i].key.clone().into(),
        move |state: &State, i| line(&rows[i], i > 0, state, &Look::new(dark, platform)),
    );
    let list = col()
        .key("macro-list")
        .w_full()
        .h(height)
        .scroll(ScrollSpec::default())
        .child(list);
    group([list], look)
}

/// A row, below the line that parts it from the one before.
fn line(each: &Macro, has_line: bool, state: &State, look: &Look) -> El {
    let edge = el().absolute(0.0, 0.0).w_full().h(1.0).fill(look.line);
    let row = content(each, state, look);
    row.children(has_line.then_some(edge))
}

fn content(each: &Macro, state: &State, look: &Look) -> El {
    let line = row().w_full().h(ROW).pl(INSET).pr(2.0).gap(NEAR).center_y();
    if state.macros.deleting.as_ref() == Some(&each.key) {
        let question = text(format!("Xoá gõ tắt “{}”?", each.key))
            .font(body())
            .color(look.text)
            .truncate();
        let name = each.key.clone();
        let delete =
            small_text_button("Xoá", look).on_press(move |state: &mut State| delete(state, &name));
        let keep = small_text_button("Huỷ", look)
            .on_press(|state: &mut State| state.macros.deleting = None);
        return line
            .child(question)
            .child(spacer())
            .child(delete)
            .child(keep);
    }
    let name = text(each.key.clone())
        .font(body())
        .color(look.text)
        .truncate();
    let content = text(each.text.replace('\n', " ⏎ "))
        .font(body())
        .color(look.quiet)
        .truncate();
    let (edited, removed) = (each.clone(), each.key.clone());
    let open = row()
        .key("edit")
        .role("button")
        .label(format!("Sửa {}: {}", each.key, each.text))
        .focusable(true)
        .grow(1.0)
        .min_w(0.0)
        .h(ROW)
        .gap(NEAR)
        .center_y()
        .on_press(move |state: &mut State, tx: &mut Tx| edit(state, edited.clone(), tx))
        .child(row().w(NAME_WIDTH).child(name).a11y_hidden())
        .child(row().grow(1.0).min_w(0.0).child(content).a11y_hidden());
    let remove = small_button("✕", "Xoá", look)
        .key("remove")
        .on_press(move |state: &mut State| state.macros.deleting = Some(removed.clone()));
    line.hover(look.kit.c.hover).child(open).child(remove)
}

fn small_text_button(name: &'static str, look: &Look) -> El {
    row()
        .key(name)
        .role("button")
        .label(name)
        .focusable(true)
        .h(22.0)
        .px(NEAR)
        .center()
        .radius(CONTROL_CORNER)
        .hover(look.kit.c.hover)
        .child(text(name).font(body()).color(look.link).a11y_hidden())
}

fn editor(draft: &Draft, look: &Look) -> El {
    let name = text_field(&draft.name, "Viết tắt", "Viết tắt, ví dụ vn", look)
        .key("macro-name")
        .on_edit_opt(|state: &mut State| state.macros.draft.as_mut().map(|draft| &mut draft.name))
        .on_submit(|state: &mut State, _| save(state));
    let content = text_input(&draft.text, body())
        .key("macro-text")
        .label("Nội dung")
        .placeholder("Nội dung, ví dụ Việt Nam", look.quiet)
        .color(look.text)
        .w_full()
        .h(62.0)
        .px(NEAR)
        .py(3.0)
        .radius(CONTROL_CORNER)
        .fill(look.group)
        .border(1.0, look.control_edge)
        .scroll(ScrollSpec::default())
        .on_edit_opt(|state: &mut State| state.macros.draft.as_mut().map(|draft| &mut draft.text))
        .on_submit(|state: &mut State, _| save(state));
    let fields = row()
        .w_full()
        .gap(NEAR)
        .items_start()
        .child(row().w(NAME_WIDTH).child(name))
        .child(row().grow(1.0).min_w(0.0).child(content));
    let hint = text("Shift+Enter để xuống dòng.")
        .font(caption())
        .color(look.quiet);
    let cancel = button("Huỷ", false, look).on_press(|state: &mut State| state.macros.draft = None);
    let save = button("Lưu", true, look).on_press(save);
    let actions = row()
        .w_full()
        .gap(NEAR)
        .center_y()
        .child(hint)
        .child(spacer())
        .child(cancel)
        .child(save);
    let editor = col()
        .w_full()
        .padding(INSET)
        .gap(NEAR)
        .child(fields)
        .child(actions);
    group([editor], look)
}

fn edit(state: &mut State, each: Macro, tx: &mut Tx) {
    state.message = None;
    state.macros.deleting = None;
    state.macros.draft = Some(Draft {
        name: TextEdit::new(each.key.clone()),
        text: TextEdit::new(each.text),
        original: each.key,
    });
    tx.focus_when_shown("macro-name", false);
}

fn save(state: &mut State) {
    let Some(draft) = &state.macros.draft else {
        return;
    };
    let (name, content) = (draft.name.text.clone(), draft.text.text.clone());
    let original = draft.original.clone();
    if let Some(problem) = problem(&name, &content, &original, state.get("macros")) {
        return state.fail(problem);
    }
    // Saving can fail, and then the old one must stay.
    if !state.change(&["macros", &name], json!(content)) {
        return;
    }
    if !original.is_empty() && original != name {
        state.change(&["macros", &original], Value::Null);
    }
    state.macros.draft = None;
    state.macros.search = TextEdit::default();
}

fn delete(state: &mut State, name: &str) {
    state.macros.deleting = None;
    // Its editor would add it again.
    if state
        .macros
        .draft
        .as_ref()
        .is_some_and(|draft| draft.original == name)
    {
        state.macros.draft = None;
    }
    state.change(&["macros", name], Value::Null);
}

/// Escape leaves the editor. Returns whether there was one to leave.
pub fn cancel(state: &mut State) -> bool {
    let was_open = state.macros.draft.take().is_some() || state.macros.deleting.take().is_some();
    if was_open {
        state.message = None;
    }
    was_open
}

fn pick_file(_: &mut State, tx: &mut Tx) {
    let options = FileDialogOptions::new()
        .message("Chọn tệp gõ tắt của EVKey, UniKey hoặc PhinKey")
        .filter("Tệp gõ tắt", &["txt"])
        .filter("Mọi tệp", &["*"]);
    tx.open_file(options, |state: &mut State, answer, _| {
        let Some(path) = state.picked(answer) else {
            return;
        };
        let count = files::read_text(&path).and_then(|text| state.import_macros(&text));
        match count {
            Ok(0) => state.fail("Không tìm thấy gõ tắt nào trong tệp này. Hãy chọn tệp gõ tắt do EVKey, UniKey hoặc PhinKey lưu."),
            Ok(count) => state.tell(format!("Đã nhập {count} gõ tắt.")),
            Err(problem) => state.fail(problem),
        }
    });
}

/// For pictures.
pub fn show_editor(state: &mut State) {
    state.macros.draft = Some(Draft {
        original: "vn".into(),
        name: TextEdit::new("vn"),
        text: TextEdit::new("Việt Nam"),
    });
    state.macros.deleting = Some("ko".into());
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_draft_that_cannot_be_saved_stays_open() {
        let mut state = State::sample();
        state.macros.draft = Some(Draft {
            original: String::new(),
            name: TextEdit::new("v n"),
            text: TextEdit::new("Việt Nam"),
        });
        save(&mut state);
        assert!(state.macros.draft.is_some() && state.message.is_some());
        assert!(cancel(&mut state) && state.message.is_none());
        assert!(!cancel(&mut state));
    }
}
