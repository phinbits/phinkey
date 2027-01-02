//! Stands in for PhinKey in tests: it keeps the settings of the test that asks.

use std::cell::RefCell;

use serde_json::{Value, json};

use crate::state::State;

thread_local! {
    static SETTINGS: RefCell<Value> = RefCell::new(State::sample().all().clone());
    static STATUS: RefCell<Value> = RefCell::new(status(json!({"state": "idle"})));
    static COMMANDS: RefCell<Vec<String>> = const { RefCell::new(Vec::new()) };
}

fn status(update: Value) -> Value {
    let can_update = !update.is_null();
    json!({"trusted": true, "problem": "", "version": "0.1.0", "can_update": can_update, "update": update})
}

/// What PhinKey says of updates from now on: nothing from a build that can't update.
pub fn say_update(update: Value) {
    STATUS.set(status(update));
}

/// The commands about updates sent since the last call.
pub fn commands() -> Vec<String> {
    COMMANDS.take()
}

pub fn ask(command: &str, path: &[&str], value: &Value) -> Result<Vec<u8>, String> {
    let answer = SETTINGS.with_borrow_mut(|settings| match command {
        "get" => settings.clone(),
        "status" => STATUS.with_borrow(Value::clone),
        "check_update" | "install_update" | "restart_update" | "open_releases" => {
            COMMANDS.with_borrow_mut(|sent| sent.push(command.to_owned()));
            json!(true)
        }
        "set" => {
            put(settings, path, value.clone());
            json!(true)
        }
        "import_settings" => {
            *settings = value.clone();
            // As the core says of a setting it doesn't know.
            json!({"skipped": !value["a_new_setting"].is_null()})
        }
        _ => json!({}),
    });
    Ok(json!({"value": answer}).to_string().into_bytes())
}

/// Nothing in place of an entry removes it, as in the core.
fn put(settings: &mut Value, path: &[&str], value: Value) {
    let (last, parents) = path.split_last().expect("a path");
    let parent = parents.iter().fold(settings, |at, name| &mut at[*name]);
    let parent = parent.as_object_mut().expect("an object");
    if value.is_null() {
        parent.remove(*last);
    } else {
        parent.insert((*last).to_owned(), value);
    }
}
