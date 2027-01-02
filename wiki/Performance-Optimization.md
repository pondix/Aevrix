# Performance engineering and optimization

Benchmark equivalent code before changing a workload; verify outputs before judging speed. General programs and array kernels use different optimizations and have different overheads. The following reference details how each optimization preserves semantics.

## Selective linking and checked arithmetic

Aevrix keeps its native C11 backend and strict checked semantics. The optimizer
improves ordinary general-purpose code, not just data-parallel kernels.

### Compiler and runtime changes

- Typed builtin calls determine which runtime modules are linked. The core
  runtime is always linked; database, standard-library, JSON and HTTP modules
  are included when needed. JSON depends on the standard library, and HTTP/AI
  depend on JSON and the standard library. No database or AI API is removed.
- Unsigned division and remainder are inlined with the same division-by-zero
  diagnostic. Constant divisors can be optimized by GCC/Clang.
- Population count and leading/trailing zero count are inlined. Zero retains
  its defined result of 64 for leading/trailing zero count.
- Generated functions inline call-depth accounting, retaining the configured
  AEVRIX_MAX_CALL_DEPTH check even for recursion.
- Unsigned arrays of at least 1,024 elements use an allocation-free, byte-wise MSD radix partition. It skips common high bytes, detects monotonic spans, permutes buckets in place and has at most eight radix levels. Small spans and finite f64 arrays use the typed introsort with bounded recursion and heapsort fallback. No managed scratch buffer is required.
- The general frontend recognizes a direct immutable array's length as the upper bound of a half-open range. It removes only the checks proven redundant for the induction index on that same descriptor. Unrelated or mutable descriptors and computed indices retain checks. Literal stores are similarly proven by the exact allocation length.
- Earlier map kernels can be composed inside later maps and reductions. The typed DAG is expanded before either C or LLVM lowering, so the final kernel traverses data without materializing intermediate arrays. See [the language reference](Language-Reference#compose-reusable-maps) for restrictions and examples.

- Fully overwritten managed array literals, clones, slices and map outputs skip duplicate zero initialization in the default allocator; allocation metadata, budget and reference counts are unchanged. Public constructors and custom allocator zeroing retain their existing behavior.

- Fully overwritten text slices, replacements, file reads and path joins skip a redundant payload zero fill and write their terminating NUL explicitly. String repetition copies the initialized prefix in exponentially growing, non-overlapping chunks instead of one copy per repetition. Custom allocator initialization and the memory budget remain unchanged.


### Measure on your own machine

Keep the previous installed native compiler as a separate executable before
installing the optimized compiler. Both compiler binaries must target the same host.

```sh
python3 bench/compare_upgrade.py --before /path/to/old/aevc \
  --after bin/aevc --iterations 8000000 --sort-rows 700000 \
  --rounds 9 --json build/upgrade-comparison.json
```

The test holds hardware, backend flags, source workloads and input values constant.
Timing rounds are randomized, medians are reported, and results are checked
against the previous compiler. The sort workload additionally checks the full
output order and a rolling checksum. Runtime timers exclude data preparation,
printing, and process startup. Build measurements include complete compilation
and linking. Reported values are not a universal language ranking.

The earlier measurement receipt is [bench/upgrade-comparison.json](https://github.com/pondix/Aevrix/blob/main/bench/upgrade-comparison.json). Current local composition, application and C comparison evidence is documented separately in [qualification evidence](Performance-Evidence#composable-kernel-and-runtime-revision-local-linux-x86-64-evidence).
The previous kernel benchmarks remain historical comparisons against equivalent C
workloads. Cross-platform and live-service qualification is tracked separately
in [tests/qualification.json](https://github.com/pondix/Aevrix/blob/main/tests/qualification.json).


### Byte-local radix and string specializations

For a radix span whose keys differ only in one byte, emit exact sorted keys from the histogram instead of permuting them. This preserves the other 56 bits, uses bounded stack storage and requires no managed scratch array. A one-byte repeat uses a bulk fill; one-byte-to-one-byte replacement writes each byte once after measuring the input length. No safety or floating-point contract is changed.

Compare a trusted preserved compiler on the same host:

```sh
python3 bench/compare_upgrade.py --before /path/to/old/aevc --after bin/aevc --iterations 5000000 --sort-rows 1000000 --rounds 21 --only u64_sort_byte single_byte_repeat single_byte_replace --json build/byte-optimizations.json
```

These workloads test specific optimizations, not whole-language or C superiority.


## Native ownership and compute dispatch

The compiler retains the typed language, reference-counted memory budget,
checked indexing, null and length checks, overlap checks, strict integer
semantics, and checked function depth. It changes code generation, not syntax.

### Ownership transfers

When a newly owned expression is immediately assigned, returned, or transferred
into a new snapshot, the native frontend moves that reference instead of
retaining and immediately releasing it. Borrowed variables still retain;
all other temporaries still release in their original lifetime scope.
Snapshot iteration holds a retained or transferred stable array descriptor.
The loop condition proves that each element index is in range. Explicit
indexed expressions retain their normal runtime checks.

This benefits allocation-heavy applications and functions that return arrays,
strings, records, dictionaries and other managed values. It cannot remove
allocations required by the semantics.

### Native kernel dispatch

Explicit parallel kernels (or eligible kernels under `--release`) now use
synchronous system-managed dispatch on macOS and Windows. macOS uses
Grand Central Dispatch; Windows uses the system thread pool. On POSIX targets
other than macOS, the established pthread create/join path is retained.
All worker callbacks finish before their invocation returns. No custom
persistent threads, shared mutable job data across invocations, or new
third-party dependencies are introduced.

For system-managed dispatch, the minimum chunk threshold is 65,536 rows per
configured worker. Smaller jobs use the serial path. The POSIX
threshold remains 262,144 rows per worker. Strict floating-point reductions
do not parallelize; the explicitly requested `--fast-math` mode allows
reassociation. Strict dot products schedule two independent products at a
time but accumulate in the exact original order, including odd-size tails.

### Reproducible measurements

The standard six synthetic kernel cases compare Aevrix with hand-fused C
using the same system C compiler and optimization flags. They report the
median of randomized runs and independently check results.

On Apple Silicon, first use the portable target benchmark:

```sh
python3 qualify.py --portable-benchmark
python3 bench/run.py --portable --rows 2000000 --rounds 21 --json build/c-comparison.json
```

Compare a previous native compiler binary saved before upgrading:

```sh
python3 bench/run.py --portable --rows 2000000 --rounds 21 --before-compiler /path/to/old/aevc --json build/paired-kernels.json
python3 bench/compare_upgrade.py --before /path/to/old/aevc --after bin/aevc --iterations 1000000 --sort-rows 300000 --rounds 9 --json build/owned-comparison.json
```

The optional previous compiler case joins the same randomized timed rounds.
The second command separately compares native application performance before
and after the optimization; the ownership workloads are not a C comparison.
Native compiler and generated program executables must match the host architecture.
Faster results on one workload do not imply faster results for every program.

The current worker cap and minimum dispatch policy are documented in the LLVM backend guide; caps above four can use smaller active batches for maps and compound reductions rather than falling back to serial execution; inexpensive unsigned reductions retain the full-cap startup threshold.

---

[Home](Home) · [Examples](Examples-Index) · [LLVM backend](Performance-Backend) · [Performance evidence](Performance-Evidence) · [Canonical repository reference](https://github.com/pondix/Aevrix/blob/main/docs/PERFORMANCE-UPGRADE.md)
