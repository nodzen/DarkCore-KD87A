#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
py=${PYTHON:-python3}
wine=${WINE:-wine64}
# The offline negative tests truncate files: never run them in build/ or near a user's DP.bin.
s=$(mktemp -d);trap 'rm -rf "$s"' EXIT
cp build/DarkCore-KD87A.bin "$s/"
cp build/DarkCore-KD87A.bin "$s/offline-fixture.bin"
for t in control/client_test flash/test_controls flash/test_probe flash/test_session;do
 file="$s/${t##*/}.exe"
 "$py" -m ziglang cc -target x86_64-windows-gnu -Os -s -UNDEBUG -Wall -Werror -Ibuild "windows/$t.c" -o "$file" \
   -lsetupapi -lhid -lbcrypt -lcfgmgr32 -lcomctl32 -lgdi32 -lshell32 -luser32 -lcomdlg32 -ladvapi32 -lws2_32
 if [ "${1:-}" != compile ];then
  "$wine" "$file"
 fi
done
