#!/bin/bash
# Runs the logic that needs no Windows on this machine, against the real core.
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
root="$(dirname "$here")"
export PATH="/opt/homebrew/opt/rustup/bin:$PATH"

cargo build --quiet --release --manifest-path "$root/Cargo.toml" -p vkey-core
mkdir -p "$root/build/windows-test"
scratch="$(mktemp -d)"
trap 'rm -rf "$scratch"' EXIT
"$here/app_name.sh" "$scratch"

portable=(command_line core debug_log edit_plan icon_colors json key_router macro_file menu_system
  menu_typing modifiers output_queue settings_file settings_model tray_model update_flow
  update_model update_teller wide_text)
sources=()
for name in "${portable[@]}"; do sources+=("$here/src/$name.cpp"); done

clang++ -std=c++20 -g -Wall -Wextra -Werror "-fsanitize=${SANITIZE:-address,undefined}" \
  -I"$here/src" -I"$root/core/include" -I"$scratch" \
  "${sources[@]}" "$here"/tests/*.cpp \
  "$root/target/release/libvkey_core.a" -o "$root/build/windows-test/tests"
TMPDIR="$scratch" "$root/build/windows-test/tests"
