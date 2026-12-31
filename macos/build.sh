#!/bin/zsh
# Builds the app into build/ for this Mac.
set -euo pipefail
cd "${0:a:h}/.."
path=(/opt/homebrew/opt/rustup/bin $path)
source ./app.sh

export MACOSX_DEPLOYMENT_TARGET=13.0
cargo build --release -p vkey-core
# SwiftPM doesn't track the static library, so make it link again.
touch macos/Sources/CVKey/empty.c
swift build -c release --package-path macos

app=build/$app_file.app
mkdir -p $app/Contents/MacOS $app/Contents/Resources
cp macos/Info.plist $app/Contents/Info.plist
cp macos/AppIcon.icns $app/Contents/Resources/
for key value in CFBundleName $app_name CFBundleExecutable $app_file \
  CFBundleShortVersionString $app_version CFBundleVersion $app_version; do
  plutil -insert $key -string $value $app/Contents/Info.plist
done
cp macos/.build/release/VKey $app/Contents/MacOS/$app_file
settings/build.sh mac $app/Contents/MacOS/PhinKeySettings
macos/sign.sh $app/Contents/MacOS/PhinKeySettings
macos/sign.sh $app
codesign --verify --strict --deep $app
print "built $PWD/$app"
