#!/bin/bash
# Builds the app into build/windows for 64-bit Windows, on this machine.
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
root="$(dirname "$here")"
target=x86_64-pc-windows-gnu
out="$root/build/windows"
objects="$out/objects"
export PATH="/opt/homebrew/opt/rustup/bin:$PATH"
cd "$root"
source ./app.sh

# Keeps the paths of this machine out of the program.
export RUSTFLAGS="--remap-path-prefix=$HOME=/home"
cargo build --release --manifest-path "$root/Cargo.toml" -p vkey-core --target "$target"
mkdir -p "$objects"
"$here/app_name.sh" "$objects"

flags=(-std=c++20 -O2 -ffunction-sections -fdata-sections -Wall -Wextra -Werror
  -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00
  -I"$root/core/include" -I"$objects")
sources=("$here"/src/*.cpp)
printf '%s\0' "${sources[@]}" | xargs -0 -P 8 -I{} sh -c '
  source="$1"; objects="$2"; shift 2
  x86_64-w64-mingw32-g++ "$@" -c "$source" -o "$objects/$(basename "$source" .cpp).o"
' sh {} "$objects" "${flags[@]}"

x86_64-w64-mingw32-windres --codepage=65001 -I"$here/src" -I"$objects" "$here/src/vkey.rc" -O coff -o "$objects/vkey.res.o"

linked=("$objects/vkey.res.o")
for source in "${sources[@]}"; do linked+=("$objects/$(basename "$source" .cpp).o"); done
x86_64-w64-mingw32-g++ -municode -mwindows -static -s \
  -Wl,--gc-sections -Wl,--dynamicbase -Wl,--high-entropy-va -Wl,--nxcompat \
  "${linked[@]}" "$root/target/$target/release/libvkey_core.a" \
  -lgdiplus -lole32 -lshell32 -luuid -luxtheme -lwtsapi32 \
  -lws2_32 -luserenv -lntdll -lbcrypt -lsynchronization \
  -o "$out/$app_file.exe"
"$root/settings/build.sh" windows "$out/VNKeySettings.exe"
echo "$out/$app_file.exe"
