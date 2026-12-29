#!/usr/bin/env bash
# Opcional: recompila os dois programas de bin/. Rode no terminal "MSYS2 UCRT64".
# pacman -S mingw-w64-ucrt-x86_64-{gcc,pkgconf,libusb,arm-none-eabi-gcc}
set -euo pipefail
cd "$(dirname "$0")"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
um() { # pasta, programa
  arm-none-eabi-gcc -mcpu=cortex-a7 -marm -mfloat-abi=soft -Os -Wall -Wextra -ffreestanding -fno-builtin \
    -fno-tree-loop-distribute-patterns -mno-unaligned-access -fno-jump-tables -nostdlib -Wl,--build-id=none \
    -T "$1/link.ld" "$1/payload.c" -o "$T/p.elf"
  arm-none-eabi-objcopy -O binary "$T/p.elf" "$T/p.bin"
  { echo "static const uint32_t payload[] = {"; od -An -v -tx4 -w4 "$T/p.bin" | sed 's/ */0x/;s/$/,/'; echo "};"; } > "$T/payload.h"
  sha256sum "$T/p.bin" | sed "s|$T/p.bin|$1/payload|"
  gcc -std=gnu11 -O2 -s -Wall -DNO_MMAP -I"$T" -I"$1" -Isunxi-tools -Isunxi-tools/include $(pkg-config --cflags libusb-1.0) -static \
    "$1/host.c" sunxi-tools/{fel_lib,soc_info,progress}.c -o "../bin/$2" $(pkg-config --libs libusb-1.0) -lws2_32 -lwinpthread
}
um leitor emmc-ler.exe
um gravador emmc-android.exe
(cd ../bin && sha256sum *.exe | tee SHA256SUMS)
