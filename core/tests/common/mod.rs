#![allow(dead_code)]

use serde_json::json;
use std::path::PathBuf;
use std::sync::atomic::{AtomicU32, Ordering};
use vkey_core::controller::{Controller, Key, Outcome};
use vkey_core::hotkey::ESCAPE;

static NEXT: AtomicU32 = AtomicU32::new(0);

/// A settings path of its own for each test; nothing is written unless the test saves.
pub fn temp_path() -> PathBuf {
    let id = NEXT.fetch_add(1, Ordering::Relaxed);
    std::env::temp_dir()
        .join(format!("vkey-test-{}-{id}", std::process::id()))
        .join("settings.json")
}

/// A text field that applies what the core asks for, the way a shell would.
pub struct Field {
    pub core: Controller,
    pub shown: String,
}

impl Field {
    pub fn vni() -> Field {
        let (mut core, problem) = Controller::open(temp_path());
        assert_eq!(problem, None);
        core.set(&["method"], json!("vni")).unwrap();
        for setting in ["restore_misspelt", "restore_english"] {
            core.set(&[setting], json!(false)).unwrap();
        }
        core.take_unsaved();
        Field {
            core,
            shown: String::new(),
        }
    }

    pub fn telex() -> Field {
        let mut field = Field::vni();
        field.core.set(&["method"], json!("telex")).unwrap();
        field
    }

    pub fn with_macros(macros: &[(&str, &str)]) -> Field {
        let mut field = Field::vni();
        for (key, value) in macros {
            field.core.set(&["macros", key], json!(value)).unwrap();
        }
        field
    }

    /// Field with some settings turned on.
    pub fn with(mut self, settings: &[&str]) -> Field {
        for setting in settings {
            self.core.set(&[setting], json!(true)).unwrap();
        }
        self
    }

    pub fn key(&mut self, ch: char) -> Outcome {
        let outcome = self.press(Key::Char(ch));
        if !outcome.consumed {
            self.shown.push(ch);
        }
        outcome
    }

    fn press(&mut self, key: Key) -> Outcome {
        let outcome = self.core.key(key, 0);
        self.apply(&outcome);
        outcome
    }

    pub fn hold(&mut self, mods: u32) {
        let outcome = self.core.modifiers(mods);
        self.apply(&outcome);
    }

    fn apply(&mut self, outcome: &Outcome) {
        if let Some(edit) = &outcome.edit {
            for _ in 0..edit.backspaces {
                assert!(self.shown.pop().is_some(), "deleted more than was typed");
            }
            self.shown.push_str(&edit.text);
        }
    }

    /// Types the keys; `<` stands for Backspace and `~` for Escape. Returns the whole field.
    pub fn type_keys(&mut self, keys: &str) -> &str {
        for ch in keys.chars() {
            if ch == '<' {
                self.shown.pop();
                self.core.key(Key::Backspace, 0);
            } else if ch == '~' {
                self.press(Key::Char(ESCAPE));
            } else {
                self.key(ch);
            }
        }
        &self.shown
    }
}

pub fn check(new: fn() -> Field, cases: &[(&str, &str)]) {
    let wrong: Vec<String> = cases
        .iter()
        .filter_map(|(keys, want)| {
            let mut field = new();
            let got = field.type_keys(keys).to_owned();
            (got != *want).then(|| format!("{keys}: want {want}, got {got}"))
        })
        .collect();
    assert!(wrong.is_empty(), "{}", wrong.join("\n"));
}
