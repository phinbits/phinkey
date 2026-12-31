//! The icon the user makes, one for each language: what is typed, picked and saved. Every change shows on
//! the bar at once. `icon_view.rs` draws it.

use std::path::PathBuf;

use rune::{AppHandle, FileDialogOptions, Pixels, PopupItem, PopupMenu, TextEdit, Tx};
use serde_json::{Value, json};
use vkey_core::key_sign;

use crate::agent;
use crate::icons::AUTOMATIC;
use crate::look::paint;
use crate::own_picture::{self, OwnPicture};
use crate::picture;
use crate::platform::Platform;
use crate::state::State;

pub const LANGUAGES: &[(&str, &str)] = &[("Tiếng Việt", "vietnamese"), ("Tiếng Anh", "english")];
const SYMBOLS: [&str; 24] = [
    "v.square.fill",
    "v.square",
    "v.circle.fill",
    "v.circle",
    "e.square.fill",
    "e.square",
    "e.circle.fill",
    "e.circle",
    "star.fill",
    "star",
    "flag.fill",
    "flag",
    "globe",
    "globe.asia.australia.fill",
    "character.bubble.fill",
    "character.bubble",
    "keyboard.fill",
    "keyboard",
    "textformat",
    "pencil",
    "heart.fill",
    "leaf.fill",
    "bolt.fill",
    "moon.fill",
];
/// Twice the height on the bar, for sharp screens.
const PREVIEW_PIXELS: u32 = 36;

#[derive(Default)]
pub struct IconEditor {
    pub is_open: bool,
    pub language: Language,
    /// What is being typed. It is saved with Enter, or by leaving the field.
    pub value: TextEdit,
    pub foreground: TextEdit,
    pub background: TextEdit,
    pub has_picture: bool,
    pub is_reading: bool,
    /// Where a picture that was read on another thread comes back to. None in tests and pictures.
    pub window: Option<AppHandle<State>>,
    /// The icons as they were when last drawn, and on a dark and a light bar both of them.
    drawn: Value,
    pub previews: [Vec<Pixels>; 2],
}

#[derive(Clone, Copy, Default, PartialEq)]
pub enum Language {
    #[default]
    Vietnamese,
    English,
}

impl Language {
    pub fn name(self) -> &'static str {
        match self {
            Language::Vietnamese => "vietnamese",
            Language::English => "english",
        }
    }
}

/// One of the texts of an icon that can be typed.
#[derive(Clone, Copy)]
pub enum Part {
    Value,
    Foreground,
    Background,
}

impl Part {
    pub fn setting(self) -> &'static str {
        match self {
            Part::Value => "value",
            Part::Foreground => "foreground",
            Part::Background => "background",
        }
    }

    pub fn edit(self, editor: &mut IconEditor) -> &mut TextEdit {
        match self {
            Part::Value => &mut editor.value,
            Part::Foreground => &mut editor.foreground,
            Part::Background => &mut editor.background,
        }
    }
}

pub fn style(state: &State) -> &Value {
    &state.get("icon")[state.icon.language.name()]
}

pub fn part<'a>(style: &'a Value, name: &str) -> &'a str {
    style[name].as_str().unwrap_or_default()
}

pub fn frame(style: &Value) -> &'static str {
    let background = part(style, "background");
    if is_key(background) {
        return "key";
    }
    if !background.is_empty() {
        return "filled";
    }
    if style["outline"] == true {
        "outline"
    } else {
        "none"
    }
}

pub fn is_key(background: &str) -> bool {
    [key_sign::RED, key_sign::BLUE].contains(&background)
}

/// What the background becomes with this frame. A key takes the colour of its language.
pub fn frame_background(frame: &str, language: Language) -> &'static str {
    match (frame, language) {
        ("filled", _) => AUTOMATIC,
        ("key", Language::Vietnamese) => key_sign::RED,
        ("key", Language::English) => key_sign::BLUE,
        _ => "",
    }
}

/// Opens or closes the editor.
pub fn toggle(state: &mut State) {
    save_typed(state);
    state.icon.is_open = !state.icon.is_open;
    fill(state);
}

/// Puts what is saved into the fields. Whatever changes the icon calls this, so that no field is left
/// with a text to be saved over the change.
pub fn fill(state: &mut State) {
    state.icon.has_picture = vkey_core::picture::png(part(style(state), "value")).is_some();
    let style = style(state);
    let text = |name| TextEdit::new(part(style, name));
    // A picture is far too long to be a text field.
    let value = if part(style, "kind") == "image" {
        TextEdit::default()
    } else {
        text("value")
    };
    let foreground = match part(style, "foreground") {
        AUTOMATIC => TextEdit::default(),
        _ => text("foreground"),
    };
    let background = match part(style, "background") {
        AUTOMATIC => TextEdit::default(),
        key if is_key(key) => TextEdit::default(),
        colour => TextEdit::new(colour),
    };
    (
        state.icon.value,
        state.icon.foreground,
        state.icon.background,
    ) = (value, foreground, background);
    refresh(state);
}

pub fn change(state: &mut State, parts: &[(&str, Value)]) {
    let mut next = style(state).clone();
    for (name, value) in parts {
        next[*name] = value.clone();
    }
    if next != *style(state) {
        state.change(&["icon", state.icon.language.name()], next);
    }
    fill(state);
}

/// Saves the fields that say something else than the settings.
pub fn save_typed(state: &mut State) {
    if !state.icon.is_open {
        return;
    }
    let saved = &style(state).clone();
    let mut changes = Vec::new();
    if part(saved, "kind") != "image" && state.icon.value.text != part(saved, "value") {
        changes.push(("value", json!(state.icon.value.text)));
    }
    for part_of in [Part::Foreground, Part::Background] {
        let name = part_of.setting();
        let typed = part_of.edit(&mut state.icon).text.trim().to_uppercase();
        // An empty field also stands for the automatic colour, and an empty background for none.
        let is_left = typed.is_empty() && (name == "background" || part(saved, name) == AUTOMATIC);
        if is_left || typed == part(saved, name) {
            continue;
        }
        if !typed.is_empty() && paint(&typed).is_none() {
            return state.fail("Chưa lưu: màu phải có dạng #C62828.");
        }
        changes.push((name, json!(typed)));
    }
    if !changes.is_empty() {
        change(state, &changes);
    }
}

pub fn choose_kind(state: &mut State, kind: &'static str) {
    // Each kind reads the value in its own way, so it starts from one that can be drawn.
    let (letter, symbol) = match (state.icon.language, state.platform) {
        (Language::Vietnamese, Platform::Mac) => ("V", "star.fill"),
        (Language::English, Platform::Mac) => ("E", "globe"),
        (Language::Vietnamese, Platform::Windows) => ("V", "E734"),
        (Language::English, Platform::Windows) => ("E", "E774"),
    };
    let value = match kind {
        "image" => "",
        "symbol" => symbol,
        _ => letter,
    };
    let old = part(style(state), "kind").to_owned();
    if old == kind {
        return;
    }
    let mut changes = vec![("kind", json!(kind)), ("value", json!(value))];
    // A picture reads the colour in its own way.
    if old == "image" || kind == "image" {
        changes.push(("foreground", json!("")));
    }
    change(state, &changes);
}

pub fn pick_image(tx: &mut Tx) {
    let options =
        FileDialogOptions::new().filter("Ảnh", &["png", "svg", "ico", "jpg", "jpeg", "gif", "bmp"]);
    tx.open_file(options, |state: &mut State, answer, _| {
        if let Some(path) = state.picked(answer) {
            use_picture(state, path);
        }
    });
}

/// Reading may take seconds, so the window goes on meanwhile.
fn use_picture(state: &mut State, path: PathBuf) {
    let picked_for = (state.icon.language, style(state).clone());
    let Some(window) = state.icon.window.clone() else {
        return keep_picture(state, picked_for, own_picture::read(&path));
    };
    state.icon.is_reading = true;
    std::thread::spawn(move || {
        let picture = own_picture::read(&path);
        window.update(move |state, _| keep_picture(state, picked_for, picture));
    });
}

fn keep_picture(
    state: &mut State,
    (language, before): (Language, Value),
    picture: Result<OwnPicture, String>,
) {
    state.icon.is_reading = false;
    // The user has chosen something else for this icon meanwhile.
    if state.get("icon")[language.name()] != before {
        return;
    }
    match picture {
        Ok(picture) => {
            let foreground = if picture.is_one_colour { AUTOMATIC } else { "" };
            let mut next = before;
            next["kind"] = json!("image");
            next["value"] = json!(picture.value);
            next["foreground"] = json!(foreground);
            state.change(&["icon", language.name()], next);
        }
        Err(problem) => state.fail(problem),
    }
}

pub fn pick_symbol(_: &mut State, tx: &mut Tx) {
    let items = SYMBOLS.map(|name| PopupItem::new(name, name).symbol(name));
    tx.popup_menu(
        PopupMenu::new().items(items),
        "symbols",
        |state: &mut State, picked, _| {
            if let Some(name) = picked {
                change(state, &[("value", json!(name))]);
            }
        },
    );
}

/// Draws the previews again when the icons have changed. Returns whether they have.
pub fn refresh(state: &mut State) -> bool {
    let icons = state.get("icon").clone();
    if !state.icon.is_open || icons == state.icon.drawn {
        return false;
    }
    let mut problem = None;
    let mut draw = |light: bool| {
        let styles = ["vietnamese", "english"].map(|language| &icons[language]);
        let drawn = styles.map(|style| {
            let request = json!({"style": style, "light": light, "size": PREVIEW_PIXELS});
            let picture = agent::ask("draw_icon", &request);
            picture.map_err(|reason| problem = Some(reason)).ok()
        });
        drawn.iter().flatten().filter_map(picture::read).collect()
    };
    state.icon.previews = [draw(false), draw(true)];
    state.icon.drawn = icons;
    if let Some(problem) = problem {
        state.fail(problem);
    }
    true
}

/// For pictures.
pub fn show_open(state: &mut State) {
    state.icon.is_open = true;
    state.icon.drawn = state.get("icon").clone();
    fill(state);
}
