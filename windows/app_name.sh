#!/bin/bash
# Writes app_name.h, the name and version from app.sh for the C++ code and the resources, into a folder.
set -euo pipefail
folder="$(mkdir -p "$1" && cd "$1" && pwd)"
cd "$(dirname "$0")/.."
source ./app.sh
cat >"$folder/app_name.h" <<END
#pragma once
#define APP_NAME "$app_name"
#define APP_VERSION "$app_version"
#define APP_VERSION_NUMBERS ${app_version//./,},0
END
