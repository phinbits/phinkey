#!/bin/bash
# Writes app_name.h, the name and version from app.sh for the C++ code and the resources, into a folder.
set -euo pipefail
folder="$(mkdir -p "$1" && cd "$1" && pwd)"
cd "$(dirname "$0")/.."
source ./app.sh
# The certificate releases are signed with, as base64. Only a release has it, and without it the
# program never updates: a build of a checkout isn't replaced by one.
certificate=
if [[ -n ${APP_VERSION:-} && -f release/certificate.pem ]]; then
  certificate=$(grep -v -- ----- release/certificate.pem | tr -d '\r\n')
fi
cat >"$folder/app_name.h" <<END
#pragma once
#define APP_NAME "$app_name"
#define APP_VERSION "$app_version"
#define APP_VERSION_NUMBERS ${app_version//./,},0
#define UPDATE_CERTIFICATE "$certificate"
END
