//! The Ứng dụng tab: which language each app starts in, and what it has of its own.

use std::collections::{BTreeMap, BTreeSet};
use std::path::Path;

use rune::{El, FileDialogOptions, Pixels, ScrollSpec, Tx, col, el, row, spacer, text};
use serde_json::{Value, json};

use crate::agent;
use crate::app_rule::{AppRule, OUTPUTS};
use crate::controls::{button, popup, segments, small_button};
use crate::look::{INSET, Look, NEAR, body, caption};
use crate::parts::{Check, control_row, empty_list, group, tick};
use crate::picture;
use crate::platform::Platform;
use crate::state::State;

const ROW: f32 = 32.0;
const TALLEST: f32 = 320.0;
const LANGUAGE_WIDTH: f32 = 190.0;
const METHODS: &[(&str, &str)] = &[
    ("Như cài đặt chung", ""),
    ("VNI", "vni"),
    ("Telex", "telex"),
];
/// PhinKey takes up to 100.
const DELAYS: [u64; 7] = [0, 2, 5, 10, 20, 50, 100];

#[derive(Default)]
pub struct Apps {
    shows_remembered: bool,
    /// Apps changed while the window is open stay listed, even when nothing of their own is left.
    touched: BTreeSet<String>,
    /// The one whose options are shown.
    open: Option<String>,
    known: BTreeMap<String, Known>,
}

/// What the system says about an app.
struct Known {
    name: Option<String>,
    icon: Option<Pixels>,
}

pub fn page(state: &State, look: &Look) -> Vec<El> {
    let memory = Check::new("per_app_memory", "Nhớ ngôn ngữ của từng ứng dụng")
        .help("Quay lại ứng dụng nào thì dùng lại ngôn ngữ đã gõ lần trước ở đó.")
        .build(state, look);
    vec![
        group([memory], look),
        list(state, look),
        footer(state, look),
    ]
}

fn rules(state: &State) -> impl Iterator<Item = (&String, AppRule<'_>)> {
    let apps = state.get("apps").as_object().into_iter().flatten();
    apps.map(|(id, rule)| (id, AppRule(rule)))
}

/// Installed apps first, each part by name.
fn listed(state: &State) -> Vec<(&String, AppRule<'_>)> {
    let apps = &state.apps;
    let is_listed = |id: &String, rule: AppRule| {
        apps.shows_remembered || rule.is_customised() || apps.touched.contains(id)
    };
    let mut listed: Vec<_> = rules(state)
        .filter(|(id, rule)| is_listed(id, *rule))
        .collect();
    listed.sort_by_key(|(id, _)| {
        let name = apps.known.get(*id).and_then(|known| known.name.as_ref());
        (name.is_none(), name.unwrap_or(id).to_lowercase())
    });
    listed
}

fn list(state: &State, look: &Look) -> El {
    let listed = listed(state);
    if listed.is_empty() {
        let reason = "Chưa có ứng dụng nào có thiết lập riêng.";
        return empty_list(reason, look);
    }
    let mut list = col()
        .key("app-list")
        .w_full()
        .max_h(TALLEST)
        .scroll(ScrollSpec::default());
    for (i, (id, rule)) in listed.into_iter().enumerate() {
        if i > 0 {
            list = list.child(el().w_full().h(1.0).fill(look.line));
        }
        list = list.child(line(id, rule, state, look));
        if state.apps.open.as_ref() == Some(id) {
            list = list.child(options(id, rule, state, look));
        }
    }
    group([list], look)
}

fn line(id: &str, rule: AppRule, state: &State, look: &Look) -> El {
    let known = state.apps.known.get(id);
    let name = known.and_then(|known| known.name.as_deref());
    let ink = if name.is_some() {
        look.text
    } else {
        look.quiet
    };
    let shown = text(name.unwrap_or(id).to_owned())
        .font(body())
        .color(ink)
        .truncate();
    let note = match name {
        None if known.is_some() => "Chưa cài".to_owned(),
        _ => rule.note(),
    };
    let note = text(note).font(caption()).color(look.quiet).truncate();
    let icon = known.and_then(|known| known.icon.as_ref());
    let icon = icon.map(|icon| el().size(20.0, 20.0).pixels(icon));
    let label = name.unwrap_or(id).to_owned();
    let (opened, removed) = (id.to_owned(), id.to_owned());
    let is_open = state.apps.open.as_deref() == Some(id);
    let more = small_button("•••", &format!("Tuỳ chọn riêng cho {label}"), look)
        .key("more")
        .expanded(is_open)
        .on_press(move |state: &mut State| {
            state.apps.touched.insert(opened.clone());
            state.apps.open = (!is_open).then(|| opened.clone());
        });
    let remove = small_button("✕", &format!("Xoá {label}"), look)
        .key("remove")
        .on_press(move |state: &mut State| {
            state.apps.touched.remove(&removed);
            state.change(&["apps", &removed], Value::Null);
        });
    let name = row().key("name").gap(NEAR).center_y().grow(1.0).min_w(0.0);
    row()
        .key(id.to_owned())
        .w_full()
        .h(ROW)
        .pl(INSET)
        .pr(4.0)
        .gap(4.0)
        .center_y()
        .child(
            name.children(icon)
                .child(shown)
                .child(note)
                .help(id.to_owned()),
        )
        .child(
            row()
                .w(LANGUAGE_WIDTH)
                .child(language(id, rule, state, look).w_full()),
        )
        .child(more)
        .child(remove)
}

fn language(id: &str, rule: AppRule, state: &State, look: &Look) -> El {
    let last = match rule.last_language() {
        _ if !state.is_on("per_app_memory") => "Như các ứng dụng khác".to_owned(),
        Some("vietnamese") => "Lần trước: Tiếng Việt".to_owned(),
        Some(_) => "Lần trước: Tiếng Anh".to_owned(),
        None => "Lần trước".to_owned(),
    };
    let choices = [
        ("last", last.as_str()),
        ("vietnamese", "Luôn là tiếng Việt"),
        ("english", "Luôn là tiếng Anh"),
    ];
    let choices = choices.map(|(id, name)| (id.to_owned(), name.to_owned()));
    let app = id.to_owned();
    popup(
        &format!("Ngôn ngữ của {id}"),
        choices.to_vec(),
        rule.language(),
        look,
        move |state, picked| {
            let next = AppRule(&state.get("apps")[&app]).with_language(picked);
            state.apps.touched.insert(app.clone());
            state.change(&["apps", &app], next);
        },
    )
}

/// What an app can have of its own besides the language.
fn options(id: &str, rule: AppRule, state: &State, look: &Look) -> El {
    let app = id.to_owned();
    let method = segments(
        "Kiểu gõ",
        METHODS,
        rule.method().unwrap_or(""),
        look,
        move |state, method| {
            // Nothing of its own leaves the app on the method for all.
            let method = if method.is_empty() {
                Value::Null
            } else {
                json!(method)
            };
            state.change(&["apps", &app, "method"], method);
        },
    );
    let app = id.to_owned();
    let outputs = OUTPUTS.map(|(id, name)| (id.to_owned(), name.to_owned()));
    let output = popup(
        "Cách ghi chữ",
        outputs.to_vec(),
        rule.output(),
        look,
        move |state, output| {
            state.change(&["apps", &app, "output"], json!(output));
        },
    );
    let app = id.to_owned();
    let mut delays = BTreeSet::from(DELAYS);
    delays.insert(rule.delay_ms());
    let delays = delays.into_iter().map(|ms| match ms {
        0 => ("0".into(), "Không nghỉ".into()),
        _ => (ms.to_string(), format!("{ms} ms")),
    });
    let delay = popup(
        "Nghỉ giữa các phím",
        delays.collect(),
        &rule.delay_ms().to_string(),
        look,
        move |state, ms| {
            state.change(
                &["apps", &app, "delay_ms"],
                json!(ms.parse::<u64>().unwrap_or(0)),
            );
        },
    );
    let app = id.to_owned();
    let (no_capitals, capitalises) = (rule.no_capitals(), state.is_on("auto_capital"));
    let capitals = tick(
        "no-capitals",
        "Không tự viết hoa",
        no_capitals,
        look,
        move |state| {
            state.change(&["apps", &app, "no_capitals"], json!(!no_capitals));
        },
    );
    let help = if capitalises {
        ""
    } else {
        "Cần bật “Tự viết hoa đầu câu” ở mục Gõ."
    };
    let capitals = capitals
        .disabled(!capitalises)
        .opacity(if capitalises { 1.0 } else { 0.5 })
        .help(help);
    let slow = "Chỉ đổi khi ứng dụng mất chữ hoặc lặp chữ.";
    col()
        .key(format!("options-{id}"))
        .w_full()
        .pl(20.0)
        .child(control_row("Kiểu gõ", "", method, look))
        .child(control_row("Cách ghi chữ", slow, output, look))
        .child(control_row("Nghỉ giữa các phím", slow, delay, look))
        .child(row().w_full().h(ROW).px(INSET).child(capitals))
}

fn footer(state: &State, look: &Look) -> El {
    let add = button("Thêm ứng dụng…", false, look).on_press(pick_app);
    let hidden = rules(state)
        .filter(|(id, rule)| !rule.is_customised() && !state.apps.touched.contains(*id));
    let hidden = hidden.count();
    let shows = state.apps.shows_remembered;
    let name = if shows {
        "Ẩn ứng dụng đã nhớ".to_owned()
    } else {
        format!("Hiện {hidden} ứng dụng đã nhớ")
    };
    let more = button(&name, false, look).on_press(move |state: &mut State| {
        state.apps.shows_remembered = !shows;
        state.apps.touched.clear();
        state.apps.open = None;
    });
    row()
        .w_full()
        .child(add)
        .child(spacer())
        .children((shows || hidden > 0).then_some(more))
}

fn pick_app(state: &mut State, tx: &mut Tx) {
    let mut options = FileDialogOptions::new().confirm_label("Thêm");
    if state.platform == Platform::Mac {
        options.directory = Some("/Applications".into());
        options = options.filter("Ứng dụng", &["app"]);
    } else {
        options = options.filter("Ứng dụng", &["exe"]);
    }
    tx.open_file(options, |state: &mut State, answer, _| {
        let Some(path) = state.picked(answer) else {
            return;
        };
        match app_id(&path) {
            Ok(id) => add(state, id),
            Err(problem) => state.fail(problem),
        }
    });
}

fn add(state: &mut State, id: String) {
    // An app that is already there keeps its settings.
    if state.get("apps").get(&id).is_none() {
        let rule = json!({"vietnamese": true, "pinned": true});
        if !state.change(&["apps", &id], rule) {
            return;
        }
    }
    state.apps.open = Some(id.clone());
    state.apps.touched.insert(id);
}

/// How PhinKey names an app: the bundle ID on macOS, the file name on Windows.
fn app_id(path: &Path) -> Result<String, String> {
    if Platform::current() == Platform::Mac {
        let id = agent::ask("app_id", &json!(path.to_string_lossy()))?;
        return id
            .as_str()
            .map(str::to_owned)
            .ok_or_else(|| "Không đọc được ứng dụng này.".into());
    }
    let name = path.file_name().unwrap_or_default();
    Ok(name.to_string_lossy().to_lowercase())
}

/// Asks for the names and icons that are still missing. Returns whether any came.
pub fn learn(state: &mut State) -> bool {
    let known = &state.apps.known;
    let new: Vec<String> = rules(state)
        .map(|(id, _)| id.clone())
        .filter(|id| !known.contains_key(id))
        .collect();
    if new.is_empty() {
        return false;
    }
    if state.platform == Platform::Windows {
        // An app there is its file name, and Windows doesn't say where the file is.
        for id in new {
            let name = Some(id.clone());
            state.apps.known.insert(id, Known { name, icon: None });
        }
        return true;
    }
    let Ok(answer) = agent::ask("describe_apps", &json!(new)) else {
        // The next reading of the settings says that PhinKey is gone.
        return false;
    };
    for id in new {
        let name = answer[&id]["name"].as_str().map(str::to_owned);
        let icon = picture::read(&answer[&id]["icon"]);
        state.apps.known.insert(id, Known { name, icon });
    }
    true
}

/// For pictures.
pub fn show_sample(state: &mut State) {
    for (id, name) in [
        ("com.google.chrome", "Google Chrome"),
        ("com.apple.notes", "Notes"),
        ("com.googlecode.iterm2", "iTerm"),
    ] {
        state.apps.known.insert(
            id.into(),
            Known {
                name: Some(name.into()),
                icon: None,
            },
        );
    }
    state.apps.known.insert(
        "com.example.old".into(),
        Known {
            name: None,
            icon: None,
        },
    );
    state.apps.open = Some("com.google.chrome".into());
}
