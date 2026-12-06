# Recompiler milestone

Plain ELF32 ARM loader and Capstone decoder; a bounded leaf-function lifter emits C++ for unconditional MOV/ADD/SUB without flags, NOP and BX LR. Unsupported instructions fail explicitly. Synthetic ARM/Thumb tests do not demonstrate game compatibility.

Pending: SELF segment reconstruction, Vita relocations, SCE import tables and NIDs, discovery of multiple functions, control flow, guest memory, flags, VFP/NEON, dispatch, C++ toolchain inside Android and generated-code execution tests.
