#!/bin/zsh
# Runs every test that needs no screen: the core, then both shells side by side.
set -euo pipefail
cd "${0:a:h}"
path=(/opt/homebrew/opt/rustup/bin $path)

cargo test --quiet -p vkey-core
cargo build --quiet --release -p vkey-core
macos/test.sh & mac=$!
windows/test.sh & windows=$!
failed=()
wait $mac || failed+=(macos)
wait $windows || failed+=(windows)
(( $#failed == 0 )) && print "all right" || { print "failed: $failed"; exit 1 }
