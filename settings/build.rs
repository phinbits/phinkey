//! Puts VNKey's icon into the Windows program. `main.rs` shows it on the window.

use std::env;
use std::path::PathBuf;
use std::process::Command;

fn main() {
    println!("cargo:rerun-if-changed=icon.rc");
    println!("cargo:rerun-if-changed=../windows/src/vkey.ico");
    if env::var("CARGO_CFG_TARGET_OS").as_deref() != Ok("windows") {
        return;
    }
    let object = PathBuf::from(env::var_os("OUT_DIR").expect("set by cargo")).join("icon.o");
    let status = Command::new("x86_64-w64-mingw32-windres")
        .args(["icon.rc", "-O", "coff", "-o"])
        .arg(&object)
        .status()
        .expect("windres, from mingw-w64, starts");
    assert!(status.success(), "windres could not read icon.rc");
    println!("cargo:rustc-link-arg-bins={}", object.display());
}
