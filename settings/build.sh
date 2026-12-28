#!/bin/zsh
# Adds the settings window in Rune to a build of the app that is already there: "mac" or "windows".
set -euo pipefail
cd "${0:a:h}/.."
path=(/opt/homebrew/opt/rustup/bin $path)
source ./app.sh
export CARGO_TARGET_DIR=$PWD/target/settings
# Keeps the paths of this machine out of the program.
export RUSTFLAGS="--remap-path-prefix=$HOME=/home"

case ${1:-} in
  mac)
    app=build/$app_file.app
    export MACOSX_DEPLOYMENT_TARGET=13.0
    cargo build --release --locked --manifest-path settings/Cargo.toml
    cp $CARGO_TARGET_DIR/release/vnkey-settings $app/Contents/MacOS/VNKeySettings
    macos/sign.sh $app/Contents/MacOS/VNKeySettings
    macos/sign.sh $app
    codesign --verify --strict --deep $app
    print "added to $PWD/$app"
    ;;
  windows)
    target=x86_64-pc-windows-gnu
    cargo build --release --locked --manifest-path settings/Cargo.toml --target $target
    cp $CARGO_TARGET_DIR/$target/release/vnkey-settings.exe build/windows/VNKeySettings.exe
    print "added to $PWD/build/windows"
    ;;
  *)
    print -u2 "usage: settings/build.sh mac|windows"
    exit 2
    ;;
esac
