#!/bin/zsh
# Signs an app bundle ad hoc, or with sign.local.sh where there is one, which git ignores: it takes
# the bundle and signs it with a certificate of that Mac. macOS ties the Accessibility permission to
# the signature, so an ad hoc build has to be allowed again after every change.
set -euo pipefail
own="${0:a:h}/sign.local.sh"
if [[ -x $own ]]; then
  $own $1
else
  codesign --force --options runtime --sign - $1
fi
