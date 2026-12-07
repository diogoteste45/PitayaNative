#!/bin/sh
set -eu
mkdir -p generated/sdk
arm-vita-eabi-gcc -marm -mcpu=cortex-a9 -nostdlib -Wl,-q,-e,module_start -o generated/sdk/homebrew.elf tests/homebrew/main.S -lSceKernelThreadMgr_stub -lSceLibKernel_stub -lSceDisplay_stub -lSceGxm_stub -lSceAudio_stub
vita-elf-create -m module_start,, generated/sdk/homebrew.elf generated/sdk/homebrew.velf
vita-make-fself generated/sdk/homebrew.velf generated/sdk/eboot.bin
arm-vita-eabi-readelf -l generated/sdk/homebrew.velf
arm-vita-eabi-objdump -d generated/sdk/homebrew.elf > generated/sdk/disassembly.txt
cat generated/sdk/disassembly.txt
