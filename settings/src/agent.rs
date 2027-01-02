//! Asks the running PhinKey, which owns the settings.

use serde_json::Value;

use crate::update::Update;

#[cfg(test)]
#[path = "agent_fake.rs"]
pub mod fake;
#[cfg_attr(target_os = "macos", path = "agent_mac.rs")]
#[cfg_attr(windows, path = "agent_windows.rs")]
#[cfg_attr(test, allow(dead_code))]
mod port;
#[cfg(test)]
use fake as asked;
#[cfg(not(test))]
use port as asked;

/// What PhinKey holds now, and why it can't type, if it can't.
pub struct Reading {
    pub settings: Value,
    pub problem: String,
    /// Whether macOS lets PhinKey type.
    pub is_trusted: bool,
    /// The tab the menu asked for since the last reading.
    pub wanted_tab: Option<String>,
    pub has_log: bool,
    /// The version that runs.
    pub version: String,
    /// Nothing in a build that can't update itself.
    pub update: Option<Update>,
}

pub fn read() -> Result<Reading, String> {
    let settings = ask("get", &Value::Null)?;
    if !settings.is_object() {
        return Err("PhinKey gửi cài đặt không đọc được.".into());
    }
    let status = ask("status", &Value::Null)?;
    let text = |name: &str| status[name].as_str().map(str::to_owned);
    let can_update = status["can_update"] == true;
    let update = can_update.then(|| Update::read(&status["update"]));
    Ok(Reading {
        settings,
        problem: text("problem").unwrap_or_default(),
        is_trusted: status["trusted"] != false,
        wanted_tab: text("tab"),
        has_log: status["has_log"] == true,
        version: text("version").unwrap_or_default(),
        update: update.transpose()?,
    })
}

pub fn set(path: &[&str], value: &Value) -> Result<(), String> {
    call("set", path, value).map(drop)
}

/// While a shortcut is recorded, PhinKey must leave the keys alone.
pub fn set_recording(on: bool) -> Result<(), String> {
    ask("recording", &Value::Bool(on)).map(drop)
}

/// For everything that isn't about one setting.
pub fn ask(command: &str, value: &Value) -> Result<Value, String> {
    call(command, &[], value)
}

fn call(command: &str, path: &[&str], value: &Value) -> Result<Value, String> {
    answer(&asked::ask(command, path, value)?)
}

/// Every answer is an object with either a "value" or an "error".
fn answer(reply: &[u8]) -> Result<Value, String> {
    let unreadable = || "PhinKey trả lời không đọc được.".to_owned();
    let mut reply: Value = serde_json::from_slice(reply).map_err(|_| unreadable())?;
    if let Some(error) = reply["error"].as_str() {
        return Err(error.to_owned());
    }
    reply
        .get_mut("value")
        .map(Value::take)
        .ok_or_else(unreadable)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn an_answer_is_a_value_or_an_error() {
        assert_eq!(answer(br#"{"value":true}"#), Ok(Value::Bool(true)));
        assert_eq!(answer(br#"{"value":null}"#), Ok(Value::Null));
        assert_eq!(answer(br#"{"error":"no"}"#), Err("no".into()));
        for bad in [&b"{"[..], b"", b"[]", b"{}"] {
            assert!(answer(bad).is_err());
        }
    }
}
