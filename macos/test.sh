#!/bin/zsh
# Runs the Mac unit tests. The Command Line Tools ship the Testing framework outside the default
# search path; with a full Xcode these flags change nothing.
set -euo pipefail
cd "${0:a:h}"
developer="$(xcode-select -p)/Library/Developer"
swift test -Xswiftc -F -Xswiftc $developer/Frameworks \
  -Xlinker -F -Xlinker $developer/Frameworks -Xlinker -rpath -Xlinker $developer/Frameworks \
  -Xlinker -rpath -Xlinker $developer/usr/lib
