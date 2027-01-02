# Direct LLVM compute backend

Aevrix can lower typed array computation kernels directly to LLVM IR and native objects. General application code and scalar-only kernels continue to use the native C11 backend. Existing types, public checked C ABI, thread scheduling and standalone executables are retained. The C backend remains the default.

## Build and run

Install the native compiler with `sh install.sh` (macOS/Linux) or `install.cmd` (Windows). For direct LLVM emission, Linux can use an installed LLVM 17–21 shared library with the native target enabled; otherwise install Clang 17 or newer. macOS and Windows use the installed Clang IR driver. Check the detected engine with `aevc --llvm-info`. Use `--llvm-cc cc` on macOS to explicitly select Apple Clang. Use a matching host architecture toolchain.

```sh
./aevc build examples/analytics.aev -o build/analytics.so --backend llvm --release
./aevc emit-ir examples/analytics.aev -o build/analytics.ll
./aevc run examples/hybrid.aev --kernels examples/analytics.aev --backend llvm --release
```

The example executable prints 40. On macOS use `.dylib` for shared libraries; on Windows use `.dll` and `aevc.cmd`. The emitted IR contains private kernel leaves only, not the public validation wrapper; use `build` for a usable library or executable. Python is not involved in compiling or executing these kernels.

## A fused computation

```aevrix
kernel total(data: u64[]) -> u64 {
    return sum(data + data * data);
}
kernel transform(data: u64[]) -> u64[] {
    return (data ^ 17) * 3;
}
```

The frontend resolves types and builds an expression DAG. The direct backend lowers that DAG to SSA instructions, forms a single traversal for maps or multiple reductions, and reuses dominating computed values. For eligible operations it emits vector loops, with scalar tails for arbitrary lengths. The checked wrapper verifies equal array lengths, non-null pointers, representable byte ranges and output disjointness before calling private machine-code leaves.

### Reuse and compose map kernels

```aevrix
kernel revenue(price: u64[], quantity: u64[]) -> u64[] => price * quantity
kernel masked(value: u64[], region: u64[], wanted: u64) -> u64[] => select(region == wanted, value, 0)
kernel total(price: u64[], quantity: u64[], region: u64[], wanted: u64) -> u64 => sum(masked(revenue(price, quantity), region, wanted))
```

Here the compiler inlines both previously declared maps into a single reduction DAG. There are no intermediate arrays or kernel calls in the final leaf; the public ABI length and pointer validation remains unchanged. This works for C11 as well as direct LLVM. Map parameters must match scalar/vector shape and type exactly, and cannot be reduced expressions. This is kernel-expression composition, not arbitrary whole-language fusion.

```sh
aevc run examples/composed_pipeline.aev --kernels examples/composed_kernels.aev --backend llvm --release
python3 bench/compare_fusion.py --before /path/to/old/aevc --after bin/aevc --json build/paired-composition.json
```

The benchmark distinguishes the old and new materialized pipeline from the new composed pipeline. It verifies checksums, records managed peak bytes and randomized same-host timing ratios. It is not a comparison with handcrafted fused C.

| Flag | Behavior |
|---|---|
| `--backend llvm` | Select direct LLVM kernel object emission. |
| `--backend c` | Use existing C11 lowering (default). |
| `--llvm-vector-width auto\|1\|2\|4\|8` | Choose automatic policy or explicit lane width; 1 permits LLVM to choose its own vectorization. |
| `--llvm-cc COMMAND` | Select an explicit Clang IR driver instead of the Linux shared-library path. |
| `--native` | Tune to the compilation host; omit for portable output. |
| `--opt-level 0..3` | Select LLVM optimization pipeline and code generation level, and the C wrapper optimization (default 3). |
| `--build-jobs 1..16` | Parallel independent C units in hybrid builds, independent of kernel workers. Default 1. |
| `--profile-build` | Print frontend/backend/total build timings on stderr. |
| `--threads N` | Maximum 1–32 workers; adapt the active count to input size and platform. Default 1. |
| `--llvm-unroll auto\|1\|2\|4\|8` | Independent scalar accumulators for eligible unsigned reductions. Auto enables four accumulators for scalar multiply reductions on ARM64; 1 disables manual unrolling. Explicit packed vector widths above one and manual unrolling are mutually exclusive. |
| `--fast-math` | Opt into relaxed floating-point ordering and finite-input assumptions in direct LLVM leaves; C runtime compilation retains finite-value checks. Never enabled implicitly. |

Strict f64 reductions retain left-to-right accumulation and do not contract multiply/add. Expressions with division are conservatively scalar-lowered; short-circuit branches preserve lazy evaluation. Unsigned arithmetic is modulo 2^64 and shift counts are masked. Explicit vector widths are ignored when semantics require scalar lowering. No LLVM backend support for sanitizer or LTO flags ; use `--backend c` for those builds.

## Reproduce the comparison

```sh
python3 bench/run.py --backend llvm --compare-backends --portable --rows 5000000 --rounds 21
```

On macOS add `--llvm-cc cc` to use Apple Clang for emitted IR. The benchmark records the engine, C compiler, flags, workload checksums, and medians for the direct LLVM backend, existing Aevrix C backend, and C implementations. Benchmark both backends and select the best for your workload; explicit SIMD width can improve or reduce speed depending on data and CPU. The direct LLVM backend is currently host-only. It does not imply a universal speed advantage over optimized C or a whole-language LLVM compiler.

## Adaptive performance

- Large x86-64 u64/f64 map outputs (at least 524288 elements per worker) use cache-line-aligned streaming stores. A short scalar prefix and tail protect arbitrary lengths and alignments. A memory fence precedes publication of the result. Small maps remain cached. Explicit `--llvm-vector-width 1|2|4|8` disables the adaptive streaming path; use it for repeated cache-resident output or to tune a workload.
- Worker limits adapt to input size. For an eligible kernel, active workers = min(limit, rows / minimum chunk size), rounded down. Maps, relaxed f64 and compound unsigned reductions (at least four reachable element operations) dispatch at min(limit, 4) active workers or more, and require at least two. Cheaper unsigned reductions preserve the full-cap dispatch threshold. The minimum chunk size is 65,536 on macOS/Windows and 262,144 elsewhere. The original fixed scheduler is retained for caps up to four; for higher caps Linux grows its bounded pool only as needed and skips inactive workers; overlapping calls may fall back to their own synchronous workers. Module unload joins the pool. macOS and Windows use OS dispatch/thread pools.
- Parallel map partitions end on 128-byte boundaries on Apple ARM64 and 64-byte boundaries elsewhere when possible, preventing two workers from writing the same output cache line. This applies to both C and LLVM lowering.
- Strict floating-point reductions calculate independent expressions in SIMD blocks (four lanes on x86-64, two on ARM64), then add each lane in the original sequence. There is no reassociation or fused multiply-add. The scalar tail retains exact order.
- Independent scalar integer accumulators on ARM64 reduce loop-carried dependencies for multiplication-heavy scalar reductions without forcing expensive packed 64-bit multiplication. Modular sums regroup exactly; scalar tails handle all lengths. Explicit `--llvm-unroll 2|4|8` is available on all LLVM targets. Auto respects explicit vector-width choices; strict f64, maps, branching sparse selects and division are unchanged.
- Pure additive unsigned sums are fused into one modulo-2^64 reduction. Float-containing kernels and non-additive post-reduction expressions remain unchanged.
- Complex scalar masked unsigned expressions with a zero arm and at least three branch input arrays evaluate only the chosen branch. The native LLVM target cost model chooses the instruction width for full-width integer multiply; portable builds do not assume host-specific instructions.
- Normal cached maps (including ARM64 integer maps) and relaxed floating-point reductions use LLVM's target vectorization and unrolling strategy rather than a forced narrow lane width. ARM64 checked leaf pointers use inbounds addressing and non-wrapping loop indices; existing x86-64 IR is unchanged. Explicit widths remain available for tuning.

To compare against an earlier native Aevrix LLVM compiler built for the same host, use `--before-compiler PATH --before-backend llvm` in the benchmark runner. Use `--native` for direct compiler builds and omit `--portable` from the benchmark runner to enable host-specific tuning. The streaming strategy is enabled on x86-64 only; ARM64 keeps cached maps. No ARM64 speedup is assumed without native evidence. Exact floating-point addition has a dependency chain, so its speed advantage is inherently workload- and CPU-dependent.

The benchmark includes an ordinary C implementation and a stronger C implementation using persistent Linux workers or the OS dispatch pool on macOS/Windows. `--workers N` sets the same maximum for both Aevrix compilers and fixed worker count for C (default 4). C parallel variants default to the full-cap threshold (worker count × 65,536 rows on macOS/Windows or × 262,144 elsewhere); override with `--c-min-rows 1048576` for historical comparisons. This aligns the full-cap threshold, not necessarily every adaptive dispatch decision; compare the fastest valid serial/parallel results, not just worker labels. Compare against both (prefer the lower C median). Warm-up is outside timing. The C map baseline uses cached stores; manually optimized C with non-temporal stores can also implement the streaming technique.

For a paired local qualification, preserve the old compiler executable **before** installing the new source, then run:

```sh
python3 qualify.py --before-compiler /path/to/old/aevc --before-backend llvm --benchmark-rounds 21
```

The previous compiler must be a trusted executable for the same host. Both versions use identical input, worker counts, math modes and randomized rounds. The evidence records its SHA-256, fastest valid variants, same-variant comparisons and individual timing samples in `build/qualification-benchmarks.json`. A speedup greater than 1 favors the new compiler; the middle 50% of round ratios (Q1–Q3) describes variability, not statistical confidence. Qualification passing means correctness and checks passed, not that Aevrix beat C.

Memory-managed application benchmarks (apart from the six foreign-buffer kernel workloads) can be reproduced with:

```sh
python3 bench/compare_allocations.py --before /path/to/old/aevc --after bin/aevc \
  --rows 8192 --iterations 5000 --rounds 11 --json build/paired-allocations.json
```

The program validates every element before timing and each timed execution's checksum against independent Python arithmetic. It measures repeated array cloning and managed kernel map output creation, excluding setup. Reusable allocations can benefit from avoiding duplicate zeroing; fresh OS pages, allocator behavior, and custom allocator initialization affect the result. No language-visible uninitialized array operation is exposed.

---

[Home](Home) · [Examples](Examples-Index) · [Performance evidence](Performance-Evidence) · [Kernels and interop](Kernels-and-Interop)
