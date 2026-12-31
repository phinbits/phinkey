//! Reading settings that a newer version wrote: all this one can read is taken. Copies already
//! installed can't learn this later.

use crate::settings::Settings;
use serde_json::{Map, Value};

impl Settings {
    /// What `given` holds, and whether anything had to be skipped: a setting this version doesn't
    /// know, or a value it can't read, which leaves that one setting as in `fallback`. What `given`
    /// leaves out gets its default. Only something that isn't an object is refused.
    pub fn read(given: &Value, fallback: &Settings) -> Result<(Settings, bool), String> {
        let Some(entries) = given.as_object() else {
            return Settings::checked(given.clone()).map(|settings| (settings, false));
        };
        if let Ok(settings) = Settings::checked(given.clone()) {
            return Ok((settings, false));
        }
        let mut reading = Reading {
            taken: Value::Object(Map::new()),
            fallback: fallback.to_value(),
            skipped: false,
        };
        for (key, value) in entries {
            // One we don't know isn't tried: each try reads all we took so far, and a file can
            // hold any number of them while the keys wait.
            if reading.fallback.get(key).is_none() {
                reading.skipped = true;
                continue;
            }
            reading.take(&mut vec![key], value);
        }
        Settings::checked(reading.taken).map(|settings| (settings, reading.skipped))
    }
}

struct Reading {
    /// Always readable as a whole.
    taken: Value,
    fallback: Value,
    skipped: bool,
}

impl Reading {
    /// Takes the value at `path`, or as much of it as can be read.
    fn take<'a>(&mut self, path: &mut Vec<&'a str>, value: &'a Value) {
        if self.put(path, value) {
            return;
        }
        // A list or a group: only the entries that can't be read are skipped.
        if let Some(entries) = value.as_object()
            && self.put(path, &Value::Object(Map::new()))
        {
            for (key, value) in entries {
                path.push(key);
                self.take(path, value);
                path.pop();
            }
            return;
        }
        self.skipped = true;
        let mut old = Some(&self.fallback);
        for key in path.iter() {
            old = old.and_then(|old| old.get(key));
        }
        if let Some(old) = old.cloned() {
            self.put(path, &old);
        }
    }

    /// Returns whether it can be read there.
    fn put(&mut self, path: &[&str], value: &Value) -> bool {
        // Deeper down nothing depends on another setting, so it is tried alone: a long table of
        // macros isn't read once for each of its entries.
        let alone = path.len() > 1;
        let mut tried = if alone {
            Value::Object(Map::new())
        } else {
            self.taken.clone()
        };
        set_at(&mut tried, path, value.clone());
        #[cfg(test)]
        FULL_READS.set(FULL_READS.get() + usize::from(!alone));
        if Settings::checked(tried).is_err() {
            return false;
        }
        set_at(&mut self.taken, path, value.clone());
        true
    }
}

fn set_at(root: &mut Value, path: &[&str], value: Value) {
    let (last, parents) = path.split_last().expect("a setting has a name");
    let mut node = root;
    for key in parents {
        let object = node.as_object_mut().expect("only objects are gone into");
        node = object
            .entry(*key)
            .or_insert_with(|| Value::Object(Map::new()));
    }
    let object = node.as_object_mut().expect("only objects are gone into");
    object.insert((*last).to_owned(), value);
}

#[cfg(test)]
thread_local! {
    static FULL_READS: std::cell::Cell<usize> = const { std::cell::Cell::new(0) };
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn unknown_settings_cost_no_full_read() {
        let mut given: Map<String, Value> = (0..5000)
            .map(|n| (format!("new_{n}"), Value::Bool(true)))
            .collect();
        given.insert("method".into(), "vni".into());
        let (_, skipped) = Settings::read(&given.into(), &Settings::default()).unwrap();
        assert!(skipped);
        assert_eq!(FULL_READS.get(), 1);
    }
}
