#!/bin/zsh
# Builds the settings window and puts it at a path: "mac" or "windows", then the path.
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
    cargo build --release --locked --target $target
    cp $CARGO_TARGET_DIR/$target/release/vnkey-settings.exe $to
    ;;
  *)
    print -u2 "unknown system: $system"
    exit 2
    ;;
esac
