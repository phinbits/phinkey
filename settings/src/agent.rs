//! Asks the running VNKey, which owns the settings.

use serde_json::Value;

#[cfg_attr(target_os = "macos", path = "agent_mac.rs")]
#[cfg_attr(windows, path = "agent_windows.rs")]
mod port;

/// What VNKey holds now, and why it can't type, if it can't.
pub struct Reading {
    pub settings: Value,
    pub problem: String,
}

pub fn read() -> Result<Reading, String> {
    let settings = call("get", &[], &Value::Null)?;
    if !settings.is_object() {
        return Err("VNKey gửi cài đặt không đọc được.".into());
    }
    let status = call("status", &[], &Value::Null)?;
    let problem = status["problem"].as_str().unwrap_or_default().to_owned();
    Ok(Reading { settings, problem })
}

pub fn set(path: &[&str], value: &Value) -> Result<(), String> {
    call("set", path, value).map(drop)
}

/// While a shortcut is recorded, VNKey must leave the keys alone.
pub fn set_recording(on: bool) -> Result<(), String> {
    call("recording", &[], &Value::Bool(on)).map(drop)
}

fn call(command: &str, path: &[&str], value: &Value) -> Result<Value, String> {
    answer(&port::ask(command, path, value)?)
}

/// Every answer is an object with either a "value" or an "error".
fn answer(reply: &[u8]) -> Result<Value, String> {
    let unreadable = || "VNKey trả lời không đọc được.".to_owned();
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
