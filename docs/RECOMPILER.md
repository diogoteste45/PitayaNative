# Recompiler milestone

Plain ELF32 ARM loader and Capstone decoder; a bounded leaf-function lifter emits C++ for unconditional MOV/ADD/SUB without flags, NOP and BX LR. Unsupported instructions fail explicitly. Synthetic ARM/Thumb tests do not demonstrate game compatibility.

Pending: SELF segment reconstruction, Vita relocations, SCE import tables and NIDs, discovery of multiple functions, control flow, guest memory, flags, VFP/NEON, dispatch, C++ toolchain inside Android and generated-code execution tests.

## Vita loader prototype

The engine accepts standard plaintext ARM ELF and SCE ELF / explicitly plaintext SELF v3 segments (uncompressed or zlib compressed). Encrypted segments are rejected without decryption. SCE relocatable PT_LOAD regions are mapped at aligned guest addresses; relocation formats 0, 1, and 2 are handled for a subset of ARM relocation types. Module-info entry, 0x24/0x34 import records and 0x20 export records are parsed and bounds-checked. SCE imports are not linked to execution yet; if imported symbols exist the engine reports the blocker. Real-title compatibility, additional relocation codes/formats, TLS and multiple modules remain unimplemented. Format offsets checked against [VitaSDK toolchain format declarations](https://github.com/vitasdk/vita-toolchain/blob/master/src/sce-elf-defs.h) and [SELF header](https://github.com/vitasdk/vita-toolchain/blob/master/src/self.h). Original implementation, synthetic tests only.
