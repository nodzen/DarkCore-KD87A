#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
py=${PYTHON:-python3}
sh tools/build.sh arm
"$py" -m ziglang cc -target x86_64-windows-gnu -Os -s -UNDEBUG -Wall -Werror \
  -Wl,--subsystem,windows -Ibuild windows/control/demo.c -o "${DEMO_OUT:-build/DarkCore-Studio-Demo.exe}" \
  -luser32 -lgdi32 -lcomdlg32
