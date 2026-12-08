# Offline HLE accounting

No new offline handlers implemented in PR #6. Named but unbound functions remain generic stubs; strict local execution stops before invoking them. No blanket success is returned for network, PSN or dialogs.

| Category | Meaning |
|---|---|
| hle_real | A bound implementation or a direct handler with functional semantics for a documented subset; not a claim of complete ABI coverage |
| stub_offline | Explicit offline behavior with documented return codes and lifecycle; currently none |
| stub_generico | Named unbound function or explicit generic error |
| ausente | No handler or stub |
| variavel_suportada | Successfully linked data symbol |
| variavel_ausente | Data import not linked |
| modulo_vinculado | Function resolved to guest code, not HLE |

Static counts are not runtime call counts. No stub counts toward completeness. PSN/network/dialog functions are not implemented by naming them.
