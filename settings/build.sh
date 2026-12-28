#!/bin/zsh
# Builds the settings window and puts it at a path: "mac" or "windows", then the path.
# For macOS a program. For Windows a static library with the typing core in it, which
# windows/build.sh links into VNKeyGUI.exe.
set -euo pipefail
system=${1:?mac or windows} to=${2:?where to put it}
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
    cp $CARGO_TARGET_DIR/release/vnkey-settings $to
    ;;
  windows)
    target=x86_64-pc-windows-gnu
    cargo rustc --release --locked --target $target --lib --crate-type staticlib -- \
      --print native-static-libs
    cp $CARGO_TARGET_DIR/$target/release/libvnkey_settings.a $to
    ;;
  *)
    print -u2 "unknown system: $system"
    exit 2
    ;;
esac
