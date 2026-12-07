# Initial shader translator

The first bounded USSE translation accepts only a single main phase, unconditional identity VMOV, and supported termination words. Vertex input is one float4 position at PA0; fragment output is F16 RGBA copied from two SA literal words. The translator reads fields and actual literal values to emit SPIR-V; unsupported predicate, bank, swizzle, mask, phase, secondary stream, or opcode throws with the offending word. It is not yet a general GXP shader translator, and it has no texture, general ALU, or varyings support.

Field facts were cross-checked against MIT-licensed [open-shacccg](https://github.com/frangarcj/open-shacccg/tree/26da8ebc44717147d002c60d4a80cd6604aace7f) (USSE VMOV and GXP literal layout). The Pitaya code is an independent bounded implementation; no Sony SDK binary or source is redistributed. CTest checks generated SPIR-V and literal mutation; graphics pipeline integration and independent validation are separate milestones.
