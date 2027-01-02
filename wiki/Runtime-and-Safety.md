# Runtime semantics, diagnostics and resource limits

The runtime combines deterministic managed-value lifetimes, checked operations and configurable memory/call depth limits. It is not a sandbox or proof of memory safety.

## Stability & diagnostics

Aevrix avoids several categories of mistakes in ordinary C by design, but it does not yet provide a fully verified memory-safety model. General programs have no raw pointer syntax; native runtime functions and foreign callers are still a trusted boundary.



### Compile-time checks

Static typing, compatible operator operands, immutable bindings, function arity, return types and vector expression constraints.



### Runtime checks

Array bounds, division and signed overflow, numeric parsing, file errors, memory budget and database result checks.



### Deterministic semantics

Left-to-right general evaluation, short-circuiting logic; strict f64 reduction order; exact modulo unsigned parallel reduction.



### Diagnostic builds

Use address and undefined-behavior sanitizers through a compatible host compiler. Some environments restrict these tools.



### Memory behavior and resource limits

Managed strings, numeric arrays and SQLite sessions and prepared statements use exact reference counts with compiler-generated cleanup at scope exit, assignment, return, break and continue. A borrowed string literal or environment value is never freed. Aliasing preserves the allocation until the last reference is released; no cycle-forming managed types exist in this release. The termination cleanup list is a fallback, not the normal allocation lifecycle. Default managed-allocation budget: 512 MiB, configurable in bytes via `AEVRIX_MEMORY_LIMIT`. `memory_live()` and `memory_peak()` report managed bytes including metadata. This is not a limit on native libraries, stack, thread memory or OS resources. Function depth is capped by `AEVRIX_MAX_CALL_DEPTH` (default 1024, 1–4096). Excess recursion fails predictably, but arbitrary foreign code or an enormous stack frame can still exhaust stack space. The runtime of general programs is single-threaded; native compute kernels can run workers without touching managed ownership state.

    AEVRIX_MEMORY_LIMIT=67108864 ./build/hello
    ./aevc build examples/hello.aev -o build/hello-debug --sanitize
    ./build/hello-debug

Use OS isolation for untrusted programs. Neither compiler nor runtime is a security sandbox. Compiler source is limited to 2 MiB / 250,000 tokens, expanded kernel expressions and generated C are bounded to control runaway compilation. Linux x86-64 ASan/UBSan and LeakSanitizer passed for the specific tested commit in [qualification evidence](Performance-Evidence); sanitizer availability depends on the host. The benchmark is not an exhaustive performance, stability or security review.

---

[Home](Home) · [Examples](Examples-Index) · [Troubleshooting](Troubleshooting) · [Release qualification](Release-Qualification) · [Canonical repository reference](https://github.com/pondix/Aevrix/blob/main/docs/LANGUAGE-REFERENCE.md)
