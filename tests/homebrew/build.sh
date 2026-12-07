#!/bin/sh
set -eu
mkdir -p generated/sdk
arm-vita-eabi-gcc -marm -mcpu=cortex-a9 -nostdlib -Wl,-q,-e,module_start -o generated/sdk/homebrew.elf tests/homebrew/main.S -lSceKernelThreadMgr_stub -lSceLibKernel_stub -lSceDisplay_stub -lSceGxm_stub -lSceAudio_stub -lSceCtrl_stub -lSceTouch_stub
vita-elf-create -m module_start,, generated/sdk/homebrew.elf generated/sdk/homebrew.velf
vita-make-fself generated/sdk/homebrew.velf generated/sdk/eboot.bin
arm-vita-eabi-readelf -l generated/sdk/homebrew.velf
arm-vita-eabi-objdump -d generated/sdk/homebrew.elf > generated/sdk/disassembly.txt
cat generated/sdk/disassembly.txt

# Independently compiled original C fixture (not copied from VitaSDK samples).
mkdir -p generated/sdk/abi
arm-vita-eabi-gcc -marm -mcpu=cortex-a9 -O1 -fno-builtin -fno-stack-protector -nostdlib -Wl,-q,-e,module_start -o generated/sdk/abi/abi.elf tests/homebrew/abi_start.S tests/homebrew/abi_probe.c -lSceLibc_stub -lSceIofilemgr_stub -lSceLibKernel_stub
vita-elf-create -m module_start,, generated/sdk/abi/abi.elf generated/sdk/abi/abi.velf
vita-make-fself generated/sdk/abi/abi.velf generated/sdk/abi/eboot.bin
arm-vita-eabi-objdump -d generated/sdk/abi/abi.elf > generated/sdk/abi/disassembly.txt

# Original multi-file C stress sample with worker thread, texture ABI, input and PCM.
mkdir -p generated/sdk/stress
arm-vita-eabi-gcc -marm -mcpu=cortex-a9 -O1 -fno-builtin -fno-stack-protector -nostdlib -Wl,-q,-e,module_start -o generated/sdk/stress/stress.elf tests/homebrew/stress_start.S tests/homebrew/stress_main.c tests/homebrew/stress_worker.c tests/homebrew/stress_media.c -lSceKernelThreadMgr_stub -lSceLibKernel_stub -lSceGxm_stub -lSceAudio_stub -lSceCtrl_stub -lSceTouch_stub
vita-elf-create -m module_start,, generated/sdk/stress/stress.elf generated/sdk/stress/stress.velf
vita-make-fself generated/sdk/stress/stress.velf generated/sdk/stress/eboot.bin
arm-vita-eabi-objdump -d generated/sdk/stress/stress.elf > generated/sdk/stress/disassembly.txt
