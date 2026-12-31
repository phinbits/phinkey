//! Has a picked picture drawn by this program, started once more for it. A file can be made to take
//! minutes, gigabytes or a crash to draw, and none of that may reach the window.

use std::io::{Read, Write};
use std::process::{Command, Stdio};
use std::sync::mpsc;
use std::thread;
use std::time::Duration;

use crate::memory_limit;
use crate::picture_drawing::{self, Source, UNREADABLE};

/// Then a command line names what to draw, the picture comes on stdin and the PNG goes to stdout.
const FLAG: &str = "--picture=";
/// A large photo takes under a second.
const PATIENCE: Duration = Duration::from_secs(5);
/// A photo of 64 million pixels, turned upright, takes less.
const MOST_MEMORY: usize = 512 << 20;
/// The exit code of an answer that says why there is no picture.
const REFUSED: i32 = 2;
/// Far more than the PNG or the reason can be.
const LONGEST_ANSWER: u64 = 1 << 20;
/// More than any file the window reads.
const LARGEST_INPUT: u64 = 32 << 20;

const TOO_COMPLICATED: &str =
    "Ảnh này quá phức tạp nên không đọc được. Hãy xuất nó thành PNG rồi chọn lại.";

/// Tests run in a test program, which can't be started this way.
#[cfg(test)]
pub fn draw(source: Source, bytes: Vec<u8>) -> Result<Vec<u8>, String> {
    picture_drawing::png(source, &bytes)
}

#[cfg(not(test))]
pub fn draw(source: Source, bytes: Vec<u8>) -> Result<Vec<u8>, String> {
    let program = std::env::current_exe().map_err(|error| format!("Chưa đọc được ảnh: {error}"))?;
    let mut command = Command::new(program);
    // The program with the window runs as the keyboard unless told otherwise.
    #[cfg(windows)]
    command.arg("--window");
    let name = match source {
        Source::Svg => "svg",
        Source::Photo => "photo",
    };
    command.arg(format!("{FLAG}{name}"));
    ask(command, bytes, PATIENCE)
}

fn ask(mut command: Command, bytes: Vec<u8>, patience: Duration) -> Result<Vec<u8>, String> {
    let failed = |error: std::io::Error| format!("Chưa đọc được ảnh: {error}");
    command.stdin(Stdio::piped()).stdout(Stdio::piped());
    let mut child = command.stderr(Stdio::null()).spawn().map_err(failed)?;
    let (stdin, stdout) = (child.stdin.take(), child.stdout.take());
    // A child that ends early leaves the rest unread, which its exit code tells.
    thread::spawn(move || stdin.map(|mut stdin| stdin.write_all(&bytes)));
    let (sender, answered) = mpsc::channel();
    thread::spawn(move || {
        let mut answer = Vec::new();
        let read = stdout.map(|out| out.take(LONGEST_ANSWER).read_to_end(&mut answer));
        sender.send(matches!(read, Some(Ok(_))).then_some(answer))
    });
    let answer = answered.recv_timeout(patience);
    if answer.is_err() {
        // It may have ended just now.
        let _ = child.kill();
    }
    let status = child.wait().map_err(failed)?;
    match (answer, status.code()) {
        (Ok(Some(png)), Some(0)) => Ok(png),
        (Ok(Some(why)), Some(REFUSED)) => {
            Err(String::from_utf8(why).unwrap_or_else(|_| UNREADABLE.into()))
        }
        _ => Err(TOO_COMPLICATED.into()),
    }
}

/// Draws and returns the exit code when this program was started for that, else nothing.
pub fn serve() -> Option<i32> {
    let source = std::env::args().find_map(|argument| match argument.strip_prefix(FLAG)? {
        "svg" => Some(Source::Svg),
        _ => Some(Source::Photo),
    })?;
    // Nobody is left to stop it when the window was closed meanwhile.
    thread::spawn(|| {
        thread::sleep(PATIENCE * 2);
        std::process::exit(1);
    });
    memory_limit::set(MOST_MEMORY);
    let mut bytes = Vec::new();
    let read = std::io::stdin().take(LARGEST_INPUT).read_to_end(&mut bytes);
    let drawn = read
        .map_err(|_| UNREADABLE.to_owned())
        .and_then(|_| picture_drawing::png(source, &bytes));
    let (answer, code) = match drawn {
        Ok(png) => (png, 0),
        Err(why) => (why.into_bytes(), REFUSED),
    };
    let mut out = std::io::stdout();
    let written = out.write_all(&answer).and_then(|()| out.flush());
    Some(if written.is_ok() { code } else { 1 })
}

#[cfg(all(test, unix))]
mod tests {
    use super::*;

    fn stand_in(script: &str, patience: Duration) -> Result<Vec<u8>, String> {
        let mut command = Command::new("sh");
        command.args(["-c", script]);
        ask(command, b"a picture".to_vec(), patience)
    }

    #[test]
    fn an_answer_is_the_png_or_the_reason() {
        let long = Duration::from_secs(30);
        assert_eq!(stand_in("cat", long), Ok(b"a picture".to_vec()));
        assert_eq!(stand_in("printf why; exit 2", long), Err("why".into()));
    }

    #[test]
    fn what_crashes_or_never_ends_is_too_complicated() {
        let long = Duration::from_secs(30);
        let crashed = stand_in("printf half; kill -ABRT $$", long);
        assert_eq!(crashed, Err(TOO_COMPLICATED.into()));
        // Returns only because the child is killed: it would sleep far past the test.
        let endless = stand_in("exec sleep 600", Duration::from_millis(100));
        assert_eq!(endless, Err(TOO_COMPLICATED.into()));
    }
}
