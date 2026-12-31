//! Starts the real program to draw a picture, as the window does.

use std::io::Write;
use std::process::{Command, Output, Stdio};

fn draw(source: &str, bytes: &[u8]) -> Output {
    let mut child = Command::new(env!("CARGO_BIN_EXE_phinkey-settings"))
        .arg(format!("--picture={source}"))
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .spawn()
        .unwrap();
    child.stdin.take().unwrap().write_all(bytes).unwrap();
    child.wait_with_output().unwrap()
}

#[test]
fn the_program_draws_a_picture_and_opens_no_window() {
    let svg = br#"<svg xmlns="http://www.w3.org/2000/svg" width="8" height="8"><circle cx="4" cy="4" r="3"/></svg>"#;
    let drawn = draw("svg", svg);
    assert_eq!(drawn.status.code(), Some(0));
    assert!(drawn.stdout.starts_with(b"\x89PNG"));

    let refused = draw("photo", b"not a picture");
    assert_eq!(refused.status.code(), Some(2));
    assert!(!refused.stdout.is_empty() && !refused.stdout.starts_with(b"\x89PNG"));
}
