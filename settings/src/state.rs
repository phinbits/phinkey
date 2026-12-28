//! A copy of the settings for the window. Every change goes to VNKey first.

use rune::{Key, KeyEvent, TextEdit, Tx};
use serde_json::{Value, json};

use crate::agent::{self, Reading};
use crate::platform::Platform;
use crate::shortcut::{Recorder, Step};

#[derive(Clone, Copy, PartialEq)]
pub enum Tab {
    Typing,
    System,
}

pub struct State {
    pub tab: Tab,
    pub platform: Platform,
    pub recorder: Recorder,
    pub sample: TextEdit,
    /// Why the last change failed, or why VNKey can't type.
    pub problem: String,
    settings: Value,
}

impl State {
    pub fn new() -> State {
        let mut state = State {
            tab: Tab::Typing,
            platform: Platform::current(),
            recorder: Recorder::default(),
            sample: TextEdit::default(),
            problem: String::new(),
            settings: Value::Null,
        };
        // A picture shows the same whether VNKey runs or not.
        if rune::is_headless() {
            state.settings = json!({"method": "vni", "switch_hotkey": "ctrl+shift", "free_marking": true,
                "spell_check": true, "restore_misspelt": true, "lock_badge": true, "start_at_login": true,
                "modern_tone": true, "telex_w": true, "start_vietnamese": true,
                "icon": crate::icons::presets(Platform::Mac)[0].json()});
        } else {
            state.take(agent::read());
        }
        state
    }

    pub fn show(&mut self, tab: Tab) {
        self.stop_recording();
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
        let (settings, problem) = match read {
            Ok(Reading { settings, problem }) => (settings, problem),
            Err(problem) => (self.settings.clone(), problem),
        };
        let changed = settings != self.settings || problem != self.problem;
        (self.settings, self.problem) = (settings, problem);
        changed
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
        let done = agent::set(&[name], &value);
        self.take(agent::read());
        if let Err(problem) = done {
            self.problem = problem;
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
            Err(problem) => self.problem = problem,
        }
    }

    fn stop_recording(&mut self) -> Option<&'static str> {
        let field = self.recorder.stop()?;
        if let Err(problem) = agent::set_recording(false) {
            self.problem = problem;
        }
        Some(field)
    }

    /// Sees every key before the controls do.
    pub fn on_key(&mut self, event: &KeyEvent, tx: &mut Tx) -> bool {
        if !self.recorder.is_recording() {
            return false;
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
        if !focused {
            self.stop_recording();
        }
    }
}
