#!/bin/zsh
# Runs every test that needs no screen: the core, then both shells and the settings window side by side.
set -euo pipefail
cd "${0:a:h}"
path=(/opt/homebrew/opt/rustup/bin $path)

cargo test --quiet -p vkey-core
cargo build --quiet --release -p vkey-core
macos/test.sh & mac=$!
windows/test.sh & windows=$!
CARGO_TARGET_DIR=$PWD/target/settings cargo test --quiet --locked --manifest-path settings/Cargo.toml & settings=$!
failed=()
wait $mac || failed+=(macos)
wait $windows || failed+=(windows)
wait $settings || failed+=(settings)
(( $#failed == 0 )) && print "all right" || { print "failed: $failed"; exit 1 }
