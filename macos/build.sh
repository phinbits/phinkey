#!/bin/zsh
# Builds the app into build/ for this Mac. With "universal", for a release: for Apple and Intel,
# into build/universal/, not signed.
set -euo pipefail
cd "${0:a:h}/.."
path=(/opt/homebrew/opt/rustup/bin $path)
source ./app.sh
kind=${1:-native}
[[ $kind == (native|universal) ]] || { print -u2 "usage: macos/build.sh [universal]"; exit 2 }

export MACOSX_DEPLOYMENT_TARGET=13.0

# SwiftPM doesn't track the static library, so make it link again.
relink() { touch macos/Sources/CVKey/empty.c }

if [[ $kind == native ]]; then
  app=build/$app_file.app
  program=macos/.build/release/VKey
  cargo build --release -p vkey-core
  relink
  swift build -c release --package-path macos
else
  app=build/universal/$app_file.app
  program=macos/.build/universal/VKey
  cargo build --release --locked -p vkey-core --target aarch64-apple-darwin --target x86_64-apple-darwin
  # Where Package.swift looks for it. The next normal build puts its own there again.
  mkdir -p target/release ${program:h}
  lipo -create target/{aarch64,x86_64}-apple-darwin/release/libvkey_core.a -output target/release/libvkey_core.a
  relink
  # One at a time: building both at once needs a full Xcode.
  for arch in arm64 x86_64; do swift build -c release --package-path macos --arch $arch; done
  lipo -create macos/.build/{arm64,x86_64}-apple-macosx/release/VKey -output $program
fi

mkdir -p $app/Contents/MacOS $app/Contents/Resources
cp macos/Info.plist $app/Contents/Info.plist
cp macos/AppIcon.icns $app/Contents/Resources/
# Only a release has the certificate, and with it updates. A build of a checkout never asks for one,
# nor is it replaced by one.
certificate=$app/Contents/Resources/certificate.pem
if [[ -n ${APP_VERSION:-} && -f release/certificate.pem ]]; then
  cp release/certificate.pem $certificate
elif [[ -e $certificate ]]; then
  # Left there by a release build into the same folder.
  mv -f $certificate build/unused-certificate.pem
fi
for key value in CFBundleName $app_name CFBundleExecutable $app_file \
  CFBundleShortVersionString $app_version CFBundleVersion $app_version; do
  plutil -insert $key -string $value $app/Contents/Info.plist
done
cp $program $app/Contents/MacOS/$app_file

if [[ $kind == native ]]; then
  settings/build.sh mac $app/Contents/MacOS/PhinKeySettings
  macos/sign.sh $app/Contents/MacOS/PhinKeySettings
  macos/sign.sh $app
  codesign --verify --strict --deep $app
else
  # The notices of others' code and fonts, which go wherever the programs do.
  python3 -I release/notices.py $app/Contents/Resources/THIRD-PARTY-NOTICES.txt
  # The release signs it: release/sign.sh.
  settings/build.sh mac-universal $app/Contents/MacOS/PhinKeySettings
fi
print "built $PWD/$app"
