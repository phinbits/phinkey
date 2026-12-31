//! What PhinKey keeps for one app.

use serde_json::{Value, json};

/// How changes reach an app: the setting and its name.
pub const OUTPUTS: [(&str, &str); 4] = [
    ("auto", "Tự động"),
    ("backspace", "Xoá lùi rồi ghi"),
    ("guard", "Sửa lỗi trình duyệt"),
    ("select", "Bôi đen rồi ghi đè"),
];

/// A copy of one entry under "apps".
#[derive(Clone, Copy)]
pub struct AppRule<'a>(pub &'a Value);

impl<'a> AppRule<'a> {
    pub fn method(self) -> Option<&'a str> {
        self.0["method"].as_str()
    }

    pub fn no_capitals(self) -> bool {
        self.0["no_capitals"] == true
    }

    pub fn output(self) -> &'a str {
        self.0["output"].as_str().unwrap_or("auto")
    }

    pub fn delay_ms(self) -> u64 {
        self.0["delay_ms"].as_u64().unwrap_or(0)
    }

    /// The language it always starts in: "vietnamese", "english", or "last" for the one used last.
    pub fn language(self) -> &'static str {
        match self.0["vietnamese"].as_bool() {
            Some(vietnamese) if self.0["pinned"] == true => name(vietnamese),
            _ => "last",
        }
    }

    pub fn last_language(self) -> Option<&'static str> {
        self.0["vietnamese"].as_bool().map(name)
    }

    /// PhinKey adds an entry for every app you type in; only some hold a choice of yours.
    pub fn is_customised(self) -> bool {
        self.language() != "last"
            || self.method().is_some()
            || self.no_capitals()
            || self.output() != "auto"
            || self.delay_ms() != 0
    }

    /// What it has of its own besides the language, in a few words.
    pub fn note(self) -> String {
        let method = self.method().map(|method| match method {
            "telex" => "Telex",
            _ => "VNI",
        });
        let capitals = self.no_capitals().then_some("không viết hoa");
        let own_output = self.output() != "auto" || self.delay_ms() != 0;
        let parts = [method, capitals, own_output.then_some("cách ghi riêng")];
        parts.into_iter().flatten().collect::<Vec<_>>().join(", ")
    }

    pub fn with_language(self, language: &str) -> Value {
        let mut next = self.0.clone();
        next["pinned"] = json!(language != "last");
        if language != "last" {
            next["vietnamese"] = json!(language == "vietnamese");
        }
        next
    }
}

fn name(vietnamese: bool) -> &'static str {
    if vietnamese { "vietnamese" } else { "english" }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_apps_with_a_choice_of_their_own_are_customised() {
        let remembered = json!({"vietnamese": true, "pinned": false, "method": null,
            "no_capitals": false, "output": "auto", "delay_ms": 0});
        assert!(!AppRule(&remembered).is_customised());
        for (name, value) in [
            ("pinned", json!(true)),
            ("method", json!("telex")),
            ("no_capitals", json!(true)),
            ("output", json!("guard")),
            ("delay_ms", json!(5)),
        ] {
            let mut rule = remembered.clone();
            rule[name] = value;
            assert!(AppRule(&rule).is_customised(), "{name}");
        }
    }

    #[test]
    fn choosing_a_language_keeps_the_rest() {
        let rule = json!({"vietnamese": true, "pinned": false, "delay_ms": 5});
        let english = AppRule(&rule).with_language("english");
        assert_eq!(AppRule(&english).language(), "english");
        assert_eq!(AppRule(&english).delay_ms(), 5);
        let last = AppRule(&english).with_language("last");
        assert_eq!(AppRule(&last).language(), "last");
        assert_eq!(AppRule(&last).last_language(), Some("english"));
    }
}
