//! A copy of the settings for the window. Every change goes to PhinKey first.

use std::path::PathBuf;

use rune::{FileDialogResult, Key, KeyEvent, TextEdit, Tx};
use serde_json::{Value, json};

use crate::agent::{self, Reading};
use crate::apps::{self, Apps};
use crate::icon_editor::{self, IconEditor};
use crate::macros::{self, Macros};
use crate::platform::Platform;
use crate::shortcut::{Recorder, Step};
use crate::update::Update;

#[derive(Clone, Copy, PartialEq)]
pub enum Tab {
    Typing,
    Macros,
    Apps,
    System,
}

impl Tab {
    /// As the menu calls it.
    fn named(name: &str) -> Option<Tab> {
        match name {
            "typing" => Some(Tab::Typing),
            "macros" => Some(Tab::Macros),
            "apps" => Some(Tab::Apps),
            "system" => Some(Tab::System),
            _ => None,
        }
    }
}

/// How the last thing the user did turned out.
pub struct Message {
    pub text: String,
    pub is_problem: bool,
}

/// What goes on only after a yes.
pub enum Waiting {
    Import(Value),
}

pub struct State {
    pub tab: Tab,
    pub platform: Platform,
    pub recorder: Recorder,
    pub sample: TextEdit,
    pub macros: Macros,
    pub apps: Apps,
    pub icon: IconEditor,
    /// Why PhinKey can't type.
    pub problem: String,
    pub is_trusted: bool,
    pub has_log: bool,
    /// The version of PhinKey that runs.
    pub version: String,
    /// Nothing in a build that can't update itself.
    pub update: Option<Update>,
    pub is_first_start: bool,
    pub message: Option<Message>,
    pub waiting: Option<Waiting>,
    settings: Value,
}

impl State {
    pub fn new() -> State {
        // A picture shows the same whether PhinKey runs or not.
        if rune::is_headless() {
            return State::sample();
        }
        let mut state = State::empty();
        let mut is_updated = false;
        for argument in std::env::args() {
            if let Some(tab) = argument.strip_prefix("--tab=").and_then(Tab::named) {
                state.tab = tab;
            }
            state.is_first_start |= argument == "--welcome";
            is_updated |= argument == "--updated";
        }
        state.take(agent::read());
        if is_updated {
            state.tell_updated();
        }
        apps::learn(&mut state);
        state
    }

    fn empty() -> State {
        State {
            tab: Tab::Typing,
            platform: Platform::current(),
            recorder: Recorder::default(),
            sample: TextEdit::default(),
            macros: Macros::default(),
            apps: Apps::default(),
            icon: IconEditor::default(),
            problem: String::new(),
            is_trusted: true,
            has_log: false,
            version: String::new(),
            update: None,
            is_first_start: false,
            message: None,
            waiting: None,
            settings: Value::Null,
        }
    }

    /// For pictures and tests.
    pub fn sample() -> State {
        let settings = json!({"method": "vni", "switch_hotkey": "ctrl+shift", "free_marking": true,
            "spell_check": true, "restore_misspelt": true, "lock_badge": true, "start_at_login": true,
            "modern_tone": true, "telex_w": true, "start_vietnamese": true, "per_app_memory": true,
            "macros_enabled": true, "macros_in_english": true,
            "macros": {"cty": "Công ty Trách nhiệm hữu hạn Một thành viên Thương mại và Dịch vụ Sao Mai",
                "ko": "không", "sdt": "số điện thoại\n0900 000 000", "vn": "Việt Nam"},
            "apps": {"com.google.chrome": {"vietnamese": true, "pinned": true, "method": "telex", "output": "guard"},
                "com.googlecode.iterm2": {"vietnamese": false, "pinned": true},
                "com.example.old": {"vietnamese": false, "pinned": true},
                "com.apple.notes": {"vietnamese": true, "pinned": false}},
            "icon": crate::icons::presets(Platform::Mac)[0].json()});
        State {
            settings,
            version: "0.1.0".into(),
            update: Some(Update::Idle),
            ..State::empty()
        }
    }

    pub fn show(&mut self, tab: Tab) {
        self.stop_recording();
        icon_editor::save_typed(self);
        self.message = None;
        self.tab = tab;
    }

    /// The tightest row: two shortcuts, spelled out.
    pub fn show_windows(&mut self) {
        self.platform = Platform::Windows;
        self.settings["switch_hotkey_2"] = json!("ctrl+shift");
        self.settings["undo_hotkey"] = json!("ctrl+shift");
    }

    /// The longest page: with the Telex options, and all that needs the spelling check dimmed.
    pub fn show_telex(&mut self) {
        self.settings["method"] = json!("telex");
        self.settings["spell_check"] = json!(false);
    }

    /// Returns whether anything shown has changed.
    pub fn take(&mut self, read: Result<Reading, String>) -> bool {
        let read = match read {
            Ok(read) => read,
            Err(problem) => {
                let changed = problem != self.problem;
                self.problem = problem;
                return changed;
            }
        };
        let wanted = read.wanted_tab.as_deref().and_then(Tab::named);
        if let Some(tab) = wanted {
            self.show(tab);
        }
        let changed = wanted.is_some()
            || read.settings != self.settings
            || (&read.problem, read.is_trusted, read.has_log)
                != (&self.problem, self.is_trusted, self.has_log)
            || (&read.version, &read.update) != (&self.version, &self.update);
        let has_new_icon = read.settings["icon"] != self.settings["icon"];
        (self.settings, self.problem) = (read.settings, read.problem);
        (self.is_trusted, self.has_log) = (read.is_trusted, read.has_log);
        (self.version, self.update) = (read.version, read.update);
        // From a tile, the menu or an import.
        if has_new_icon {
            icon_editor::fill(self);
        }
        changed
    }

    /// Everything that comes from PhinKey, a moment after it changed there.
    pub fn follow(&mut self, read: Result<Reading, String>) -> bool {
        let changed = self.take(read);
        let learned = apps::learn(self);
        icon_editor::refresh(self) || learned || changed
    }

    pub fn all(&self) -> &Value {
        &self.settings
    }

    pub fn tell(&mut self, text: impl Into<String>) {
        self.message = Some(Message {
            text: text.into(),
            is_problem: false,
        });
    }

    /// After a restart into a newer version. Nothing is said when PhinKey gave no version.
    pub fn tell_updated(&mut self) {
        if !self.version.is_empty() {
            self.tell(format!("Đã cập nhật lên {}.", self.version));
        }
    }

    pub fn fail(&mut self, text: impl Into<String>) {
        self.message = Some(Message {
            text: text.into(),
            is_problem: true,
        });
    }

    /// The file chosen in the system's window, if one was.
    pub fn picked(&mut self, answer: FileDialogResult) -> Option<PathBuf> {
        self.message = None;
        answer.unwrap_or_else(|problem| {
            self.fail(format!("Không mở được cửa sổ chọn tệp: {problem}"));
            None
        })
    }

    pub fn is_on(&self, name: &str) -> bool {
        self.settings[name].as_bool().unwrap_or(false)
    }

    pub fn text(&self, name: &str) -> &str {
        self.settings[name].as_str().unwrap_or_default()
    }

    pub fn get(&self, name: &str) -> &Value {
        &self.settings[name]
    }

    /// For all apps or for one of them. The Telex options are hidden from everyone else.
    pub fn uses_telex(&self) -> bool {
        let telex = |of: &Value| of["method"] == "telex";
        telex(&self.settings)
            || self.settings["apps"]
                .as_object()
                .is_some_and(|apps| apps.values().any(telex))
    }

    pub fn set(&mut self, name: &str, value: Value) {
        self.change(&[name], value);
    }

    /// Returns whether PhinKey took it.
    pub fn change(&mut self, path: &[&str], value: Value) -> bool {
        self.message = None;
        let done = agent::set(path, &value);
        self.take(agent::read());
        done.map_err(|problem| self.fail(problem)).is_ok()
    }

    /// Something for PhinKey to do, whose outcome shows in its status.
    pub fn command(&mut self, command: &str) {
        self.message = None;
        let done = agent::ask(command, &Value::Null);
        self.take(agent::read());
        if let Err(problem) = done {
            self.fail(problem);
        }
    }

    pub fn import_macros(&mut self, text: &str) -> Result<u64, String> {
        let count = agent::ask("import_macros", &json!(text))?;
        self.take(agent::read());
        Ok(count.as_u64().unwrap_or(0))
    }

    /// The user said yes.
    pub fn go_on(&mut self) {
        let Some(Waiting::Import(settings)) = self.waiting.take() else {
            return;
        };
        let done = agent::ask("import_settings", &settings);
        self.follow(agent::read());
        match done {
            Ok(answer) if answer["skipped"] == true => {
                self.tell("Đã nhập cài đặt. Một số thiết lập không đọc được nên được bỏ qua.")
            }
            Ok(_) => self.tell("Đã nhập cài đặt."),
            Err(problem) => self.fail(problem),
        }
    }

    pub fn toggle(&mut self, name: &str) {
        self.set(name, json!(!self.is_on(name)))
    }

    pub fn toggle_recording(&mut self, field: &'static str, allows_escape: bool) {
        let was_on = self.recorder.is_on(field);
        self.stop_recording();
        if was_on {
            return;
        }
        match agent::set_recording(true) {
            Ok(()) => self.recorder.start(field, allows_escape),
            Err(problem) => self.fail(problem),
        }
    }

    fn stop_recording(&mut self) -> Option<&'static str> {
        let field = self.recorder.stop()?;
        if let Err(problem) = agent::set_recording(false) {
            self.fail(problem);
        }
        Some(field)
    }

    /// Sees every key before the controls do.
    pub fn on_key(&mut self, event: &KeyEvent, tx: &mut Tx) -> bool {
        if !self.recorder.is_recording() {
            // Windows has Alt+F4 for this.
            if self.platform == Platform::Mac && event.is_command('w') {
                tx.close_window();
                return true;
            }
            return matches!(event.key, Key::Escape) && macros::cancel(self);
        }
        match self.recorder.take(event, tx.key_base()) {
            Step::Going => {}
            Step::Cancelled => drop(self.stop_recording()),
            Step::Done(shortcut) => {
                if let Some(field) = self.stop_recording() {
                    self.set(field, json!(shortcut));
                }
            }
        }
        true
    }

    /// Rune reports modifiers only here, once let go.
    pub fn on_key_up(&mut self, event: &KeyEvent, tx: &mut Tx) -> bool {
        matches!(event.key, Key::Modifier { .. }) && self.on_key(event, tx)
    }

    pub fn on_focus(&mut self, focused: bool, _: &mut Tx) {
        if focused && !rune::is_headless() {
            // The menu may have asked for a tab.
            self.follow(agent::read());
        } else {
            self.stop_recording();
            icon_editor::save_typed(self);
        }
    }
}
