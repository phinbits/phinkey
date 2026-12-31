# PhinKey

A Vietnamese keyboard (Telex and VNI) for macOS and Windows. A Rust typing core (`core/`) is shared by
a Swift app (`macos/`), a C++ app (`windows/`) and a settings window in Rust (`settings/`). The
[README](README.md) says what it does.

## Toolchain

- Rust (releases use 1.101.0) and the Xcode Command Line Tools, on a Mac.
- For the Windows programs: `brew install mingw-w64` and `rustup target add x86_64-pc-windows-gnu`.
- Oldest systems: macOS 13, Windows 10.

## Commands

```sh
./test.sh                  # all tests that need no screen
cargo fmt --all --check    # format, then the same for the settings window:
cargo fmt --manifest-path settings/Cargo.toml --check
macos/build.sh             # build/PhinKey.app
windows/build.sh           # build/windows/PhinKey.exe and PhinKeyLite.exe
release/test.sh            # tests the release scripts
```

On Linux, `cargo test -p vkey-core` and `windows/test.sh` (needs `clang++`) also run.

## Rules

- The app was once called VKey. The settings folder, the Windows Run entry and the mutex keep the name
  `VKey`, so that settings and autostart survive. Don't change them, or the app ID
  `com.phinbits.phinkey`, which macOS ties the permissions to.
- Menus and messages are in Vietnamese. macOS and Windows offer the same ones, so change both.
- Never log or save what is typed.
- Code that runs in the keyboard hook or event tap must not block.
- `core/include/vkey.h` is written by hand: keep it in step with the Rust side.
- A new Windows source file that needs no Windows goes into the list in `windows/test.sh`.
- Rune, the UI library of the settings window, is pinned to a commit. Bump it only on purpose.
- A built app is a real keyboard and uses the same settings as an installed one.
- `macos/trial.sh` takes over the keyboard and the screen. Ask the person at the Mac first.
- `release/` (except `app.conf`) and `.github/next-version.sh` are the same as in Sysbeat. Change both.
- A new library needs a licence that `release/notices.py` allows, or the release fails.
