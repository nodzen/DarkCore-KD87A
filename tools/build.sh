#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
py=${PYTHON:-python3}
mkdir -p build
"$py" tools/version.py
"$py" tools/catalog.py
obj=$(mktemp -d)
trap 'rm -rf "$obj"' EXIT
export LC_ALL=C
# Keep link order explicit: register layout and instruction cost are tested on the linked binary.
for f in service/service rgb/solid rgb/effects rgb/light input/meter board/startup board/usbd board/control board/fmc device/storage device/usb keyboard debounce hid; do
  opt=-Oz
  case "$f" in board/startup|board/usbd|rgb/effects|rgb/light|keyboard|debounce|hid) opt=-O2;; esac
  o="$obj/${f##*/}.o"
  clang -target arm-none-eabi -mcpu=cortex-m23 -mthumb -ffreestanding -std=c11 -Ibuild "$opt" \
    -ffunction-sections -fdata-sections -Wall -Wextra -Werror -c "firmware/$f.c" -o "$o"
done
"$py" -m ziglang ld.lld -m armelf --entry=reset --gc-sections --defsym=ORIGIN_BASE=0 \
 --defsym=RAM_BASE=0x20000000 --defsym=MAX_CODE=0x9800 --defsym=STACK_TOP=0x20002000 \
 -T firmware/board/target.ld "$obj"/*.o -o build/core.elf
"$py" tools/pack.py
if [ "${1:-}" = arm ];then exit 0;fi
"$py" -m ziglang cc -target x86_64-windows-gnu -Os -s -UNDEBUG -Wall -Werror -Wl,--subsystem,windows -Ibuild windows/control/client.c -o build/DarkCore-Control.exe -lhid -lsetupapi -luser32 -lgdi32 -lcomdlg32 -ladvapi32
"$py" -m ziglang cc -target x86_64-windows-gnu -Os -s -UNDEBUG -Wall -Werror -Wl,--subsystem,windows -Ibuild windows/flash/guard.c -o build/DarkCore-Flash.exe -lsetupapi -lhid -lbcrypt -lcfgmgr32 -lcomctl32 -lgdi32 -lshell32 -luser32 -ladvapi32 -lcomdlg32

"$py" tools/normalize_pe.py
