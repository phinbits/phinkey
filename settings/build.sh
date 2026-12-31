#!/bin/zsh
# Builds the settings window and puts it at a path: "mac", "mac-universal" or "windows", then the path.
# For macOS a program, "mac-universal" one for Apple and Intel. For Windows a static library with the typing core in it, which
# windows/build.sh links into PhinKeyGUI.exe.
set -euo pipefail
system=${1:?mac, mac-universal or windows} to=${2:?where to put it}
to=${to:A}
cd "${0:a:h}"
path=(/opt/homebrew/opt/rustup/bin $path)
export CARGO_TARGET_DIR=$PWD/../target/settings
# Keeps the paths of this machine out of the program.
export RUSTFLAGS="--remap-path-prefix=$HOME=/home"

case $system in
  mac)
    export MACOSX_DEPLOYMENT_TARGET=13.0
    cargo build --release --locked
    cp $CARGO_TARGET_DIR/release/phinkey-settings $to
    ;;
  mac-universal)
    export MACOSX_DEPLOYMENT_TARGET=13.0
    cargo build --release --locked --target aarch64-apple-darwin --target x86_64-apple-darwin
    lipo -create $CARGO_TARGET_DIR/{aarch64,x86_64}-apple-darwin/release/phinkey-settings -output $to
    ;;
  windows)
    target=x86_64-pc-windows-gnu
    cargo rustc --release --locked --target $target --lib --crate-type staticlib
    cp $CARGO_TARGET_DIR/$target/release/libphinkey_settings.a $to
    ;;
  *)
    print -u2 "unknown system: $system"
    exit 2
    ;;
esac
