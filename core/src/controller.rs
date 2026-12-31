//! Joins typing, settings, app memory and the switch shortcut. Shells talk only to this.

use crate::auto_switch::Switched;
use crate::hotkey::{self, Hotkey, Watcher};
use crate::settings::{self, Output, Settings};
use crate::text::{Edit, Ending, Typing};
use crate::word::Rules;
use serde_json::Value;
use std::path::{Path, PathBuf};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Key {
    /// Text the key types. Enter is `\r` and Tab is `\t`.
    Char(char),
    Backspace,
    /// Arrows, a mouse click: anything that may move the caret.
    Jump,
}

#[derive(Debug, Default, PartialEq, Eq)]
pub struct Outcome {
    /// Make this edit before anything else.
    pub edit: Option<Edit>,
    /// Swallow the key itself. When false the key still goes to the app, after the edit.
    pub consumed: bool,
    /// The language changed, so the icon must too.
    pub switched: bool,
}

enum Shortcut {
    Switch,
    Undo,
}

pub struct Controller {
    settings: Settings,
    dirty: bool,
    vietnamese: bool,
    /// The language of apps without a rule while app memory is off.
    shared: bool,
    app: String,
    app_is_browser: bool,
    typing: Typing,
    /// One for each switch shortcut.
    switches: [Watcher; 2],
    undo: Watcher,
    /// The last automatic switch, while it can still be undone.
    switched: Option<Switched>,
    /// The unreadable settings file is still in place, and saving would overwrite it.
    keeps_file: bool,
    opened: Opened,
}

/// How the settings file was found at start. Keep in step with `vkey.h`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u32)]
pub enum Opened {
    /// Read whole, not there, or partly unreadable as the user was told before.
    Whole,
    /// Unreadable and moved aside.
    Broken,
    /// Partly unreadable, and a copy was kept just now.
    Skipped,
    /// Unreadable in part or whole and no copy could be made: nothing is written over it.
    Kept,
}

fn read_at_start(path: &Path) -> (Settings, Opened, Option<String>) {
    match Settings::load(path) {
        Ok((settings, false)) => (settings, Opened::Whole, None),
        Ok((settings, true)) => match settings::keep_copy(path) {
            Ok(None) => (settings, Opened::Whole, None),
            Ok(Some(copy)) => {
                let name = copy.file_name().unwrap_or_default().to_string_lossy();
                (settings, Opened::Skipped, Some(name.into_owned()))
            }
            Err(problem) => (settings, Opened::Kept, Some(problem)),
        },
        Err(problem) => match settings::set_aside(path) {
            Ok(()) => (Settings::default(), Opened::Broken, Some(problem)),
            Err(unmoved) => {
                let problems = format!("{problem}; {unmoved}");
                (Settings::default(), Opened::Kept, Some(problems))
            }
        },
    }
}

impl Controller {
    /// Starts with what can be read of the file. The second value is for the user: why it couldn't
    /// be read, or for `Opened::Skipped` the name of the copy that was kept.
    pub fn open(path: PathBuf) -> (Controller, Option<String>) {
        let (settings, opened, problem) = read_at_start(&path);
        let mut controller = Controller {
            vietnamese: settings.start_vietnamese,
            shared: settings.start_vietnamese,
            settings: Settings::default(),
            dirty: false,
            app: String::new(),
            app_is_browser: false,
            typing: Typing::default(),
            switches: Default::default(),
            undo: Watcher::default(),
            switched: None,
            // Without a copy of what we couldn't read, the file must stay as it is.
            keeps_file: opened == Opened::Kept,
            opened,
        };
        controller.apply(settings);
        controller.dirty = false;
        (controller, problem)
    }

    pub fn opened(&self) -> Opened {
        self.opened
    }

    pub fn settings(&self) -> &Settings {
        &self.settings
    }

    pub fn vietnamese(&self) -> bool {
        self.vietnamese
    }

    pub fn key(&mut self, key: Key, mods: u32) -> Outcome {
        let is_plain = mods & !hotkey::SHIFT == 0;
        match key {
            Key::Char(ch) => match self.shortcut(|watcher| watcher.key(ch, mods)) {
                Some(Shortcut::Switch) => self.switch(true),
                Some(Shortcut::Undo) => self.undo().unwrap_or_else(|| self.pass()),
                None if is_plain && ch != hotkey::ESCAPE => self.type_char(ch),
                None => self.pass(),
            },
            Key::Backspace if is_plain => {
                self.cancel_shortcuts();
                self.switched = None;
                let rules = self.rules();
                self.typing.backspace(&rules);
                Outcome::default()
            }
            _ => self.pass(),
        }
    }

    /// Call on every modifier change: a shortcut may be made of modifiers only.
    pub fn modifiers(&mut self, mods: u32) -> Outcome {
        match self.shortcut(|watcher| watcher.modifiers(mods)) {
            Some(Shortcut::Switch) => self.switch(false),
            // The app already knows the modifier is down, so it has to see it go up as well.
            Some(Shortcut::Undo) => Outcome {
                consumed: false,
                ..self.undo().unwrap_or_default()
            },
            None => Outcome::default(),
        }
    }

    /// Every watcher has to see the key, whichever answers.
    fn shortcut(&mut self, mut fires: impl FnMut(&mut Watcher) -> bool) -> Option<Shortcut> {
        let [first, second] = &mut self.switches;
        let switches = fires(first) | fires(second);
        let undoes = fires(&mut self.undo);
        if switches {
            Some(Shortcut::Switch)
        } else {
            undoes.then_some(Shortcut::Undo)
        }
    }

    fn cancel_shortcuts(&mut self) {
        self.switches.iter_mut().for_each(Watcher::cancel);
        self.undo.cancel();
    }

    fn switch(&mut self, consumed: bool) -> Outcome {
        self.change_language(!self.vietnamese);
        let rules = self.rules();
        Outcome {
            edit: self.typing.retype(&rules),
            consumed,
            switched: true,
        }
    }

    fn undo(&mut self) -> Option<Outcome> {
        if let Some(switched) = self.switched.take() {
            self.set_vietnamese(false);
            return Some(Outcome {
                edit: switched.undo(),
                consumed: true,
                switched: true,
            });
        }
        let edit = self.typing.undo_marks()?;
        Some(Outcome {
            edit: Some(edit),
            consumed: true,
            switched: false,
        })
    }

    /// Leaves the key to the app, where it may move the caret.
    fn pass(&mut self) -> Outcome {
        self.jump();
        Outcome::default()
    }

    fn type_char(&mut self, ch: char) -> Outcome {
        let rules = self.rules();
        let macros_on =
            self.settings.macros_enabled && (self.vietnamese || self.settings.macros_in_english);
        // Without the spell check, marks on other words are wanted.
        let restores = self.settings.spell_check && self.settings.restore_misspelt;
        let ending = Ending {
            macros: macros_on.then_some(&self.settings.macros),
            restores_misspelt: restores,
            restores_english: restores && self.settings.restore_english,
        };
        let edit = self.typing.insert(ch, &rules, ending);
        let read = match &edit {
            None if self.may_auto_switch() => self.auto_switch(),
            _ => None,
        };
        let switched = read.is_some();
        let edit = read.or(edit);
        // Later words are the user's own: only the letters right after the switch go with it.
        if !switched && (edit.is_some() || !ch.is_alphanumeric()) {
            self.switched = None;
        } else if let Some(last) = self.switched.as_mut().filter(|_| !switched) {
            last.typed(ch);
        }
        // Enter and Tab still have to reach the app after the edit.
        Outcome {
            consumed: edit.is_some() && !ch.is_control(),
            edit,
            switched,
        }
    }

    fn may_auto_switch(&self) -> bool {
        let rule = self.settings.apps.get(&self.app);
        let is_always_english = rule.is_some_and(|r| r.pinned && r.vietnamese == Some(false));
        self.settings.auto_switch && !self.vietnamese && !is_always_english
    }

    /// Changes to Vietnamese when the word just finished is clearly Vietnamese.
    fn auto_switch(&mut self) -> Option<Edit> {
        let (edit, switched) = self.typing.read_vietnamese(&self.rules_in(true))?;
        self.change_language(true);
        self.switched = Some(switched);
        Some(edit)
    }

    /// Forgets the current word: the caret moved or the text changed under us.
    pub fn jump(&mut self) {
        self.cancel_shortcuts();
        self.switched = None;
        self.typing.reset();
    }

    pub fn set_vietnamese(&mut self, vietnamese: bool) {
        self.change_language(vietnamese);
        self.typing.reset();
    }

    fn change_language(&mut self, vietnamese: bool) {
        self.vietnamese = vietnamese;
        self.switched = None;
        let pinned = self.settings.apps.get(&self.app).is_some_and(|r| r.pinned);
        if pinned {
            return;
        }
        if !self.settings.per_app_memory {
            self.shared = vietnamese;
        } else if !self.app.is_empty() {
            let rule = self.settings.apps.entry(self.app.clone()).or_default();
            self.dirty |= rule.vietnamese != Some(vietnamese);
            rule.vietnamese = Some(vietnamese);
        }
    }

    /// The app in front changed. True when that changed the language.
    pub fn switch_app(&mut self, id: &str, is_browser: bool) -> bool {
        self.jump();
        self.app = id.to_lowercase();
        self.app_is_browser = is_browser;
        let before = self.vietnamese;
        self.vietnamese = match self.remembered() {
            Some(vietnamese) => vietnamese,
            None if self.settings.per_app_memory => self.settings.start_vietnamese,
            None => self.shared,
        };
        self.vietnamese != before
    }

    /// The language the settings hold for the app in front.
    fn remembered(&self) -> Option<bool> {
        let rule = self.settings.apps.get(&self.app)?;
        let applies = self.settings.per_app_memory || rule.pinned;
        rule.vietnamese.filter(|_| applies)
    }

    /// How to write into the app in front, and the pause between simulated keys.
    pub fn output(&self) -> (Output, u32) {
        let (output, delay) = self
            .settings
            .apps
            .get(&self.app)
            .map_or((Output::Auto, 0), |rule| (rule.output, rule.delay_ms));
        match output {
            Output::Auto if self.app_is_browser => (Output::Guard, delay),
            Output::Auto => (Output::Backspace, delay),
            chosen => (chosen, delay),
        }
    }

    pub fn set(&mut self, path: &[&str], value: Value) -> Result<(), String> {
        let next = self.settings.with(path, value)?;
        self.apply(next);
        Ok(())
    }

    /// Replaces every setting with those of an exported file. Returns whether some were skipped,
    /// being from a newer version.
    pub fn import_settings(&mut self, content: &str) -> Result<bool, String> {
        let value = serde_json::from_str(content).map_err(|e| e.to_string())?;
        let (next, skipped) = Settings::read(&value, &self.settings)?;
        self.apply(next);
        Ok(skipped)
    }

    pub fn import_macros(&mut self, content: &str) -> usize {
        let found = crate::macro_file::parse_file(content);
        let count = found.len();
        let mut next = self.settings.clone();
        next.macros.extend(found);
        self.apply(next);
        count
    }

    /// The settings to write to disk, if they changed since the last call.
    pub fn take_unsaved(&mut self) -> Option<String> {
        let saves = std::mem::take(&mut self.dirty) && !self.keeps_file;
        saves.then(|| self.settings.to_text())
    }

    fn apply(&mut self, settings: Settings) {
        let (rules, remembered) = (self.rules(), self.remembered());
        // Every way in validates the shortcuts, so these can only be valid ones.
        let hotkeys = [&settings.switch_hotkey, &settings.switch_hotkey_2];
        for (watcher, hotkey) in self.switches.iter_mut().zip(hotkeys) {
            watcher.set(Hotkey::parse(hotkey).unwrap_or_default());
        }
        self.undo
            .set(Hotkey::parse(&settings.undo_hotkey).unwrap_or_default());
        self.settings = settings;
        self.dirty = true;
        if self.remembered() != remembered {
            self.vietnamese = self.remembered().unwrap_or(self.vietnamese);
        }
        // Any other change leaves the word alone: it may be the one being typed into the settings.
        if self.rules() != rules {
            self.switched = None;
            self.typing.reset();
        }
    }

    fn rules(&self) -> Rules {
        self.rules_in(self.vietnamese)
    }

    fn rules_in(&self, vietnamese: bool) -> Rules {
        let settings = &self.settings;
        let app = settings.apps.get(&self.app);
        let method = app.and_then(|rule| rule.method).unwrap_or(settings.method);
        Rules {
            method: vietnamese.then_some(method),
            modern_tone: self.settings.modern_tone,
            free_marking: self.settings.free_marking,
            spell_check: self.settings.spell_check,
            foreign: settings.foreign_initials,
            telex_w: settings.telex_w,
            telex_brackets: settings.telex_brackets,
            capitals: vietnamese
                && settings.auto_capital
                && !app.is_some_and(|rule| rule.no_capitals),
        }
    }
}
