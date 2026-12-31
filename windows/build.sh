#!/bin/bash
# Builds the app into build/windows for 64-bit Windows, on this machine: PhinKey.exe, with the
# settings window inside, and PhinKeyLite.exe, which is the same without it.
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
cargo build --release --locked --manifest-path "$root/Cargo.toml" -p vkey-core --target "$target"
mkdir -p "$objects"
"$here/app_name.sh" "$objects"
# Holds the typing core too: two Rust libraries in one program would hold two standard libraries.
"$root/settings/build.sh" windows "$objects/libphinkey_settings.a"

flags=(-std=c++20 -O2 -ffunction-sections -fdata-sections -Wall -Wextra -Werror
  -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00
  -I"$root/core/include" -I"$objects")
sources=("$here"/src/*.cpp)
x86_64-w64-mingw32-windres --codepage=65001 -I"$here/src" -I"$objects" "$here/src/vkey.rc" -O coff -o "$objects/vkey.res.o"

# build <program name> <Rust library> [compiler flags]
build() {
  local name="$1" library="$2" folder="$objects/$1"
  shift 2
  mkdir -p "$folder"
  printf '%s\0' "${sources[@]}" | xargs -0 -P 8 -I{} sh -c '
    source="$1"; folder="$2"; shift 2
    x86_64-w64-mingw32-g++ "$@" -c "$source" -o "$folder/$(basename "$source" .cpp).o"
  ' sh {} "$folder" "${flags[@]}" "$@"

  local linked=("$objects/vkey.res.o") source
  for source in "${sources[@]}"; do linked+=("$folder/$(basename "$source" .cpp).o"); done
  x86_64-w64-mingw32-g++ -municode -mwindows -static -s \
    -Wl,--gc-sections -Wl,--dynamicbase -Wl,--high-entropy-va -Wl,--nxcompat \
    "${linked[@]}" "$library" \
    -lgdiplus -lole32 -lshell32 -lshlwapi -luuid -luxtheme -lwtsapi32 \
    -lws2_32 -luserenv -lntdll -lbcrypt -lsynchronization -ldbghelp -lwinhttp -lcrypt32 \
    -o "$out/$name.exe"
  echo "$out/$name.exe"
}

build "$app_file" "$objects/libphinkey_settings.a" -DPHINKEY_GUI
build "${app_file}Lite" "$root/target/$target/release/libvkey_core.a"
