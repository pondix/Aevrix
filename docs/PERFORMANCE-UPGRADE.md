# Selective linking and checked arithmetic

Aevrix keeps its native C11 backend and strict checked semantics. The optimizer
improves ordinary general-purpose code, not just data-parallel kernels.

## Compiler and runtime changes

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
- Earlier map kernels can be composed inside later maps and reductions. The typed DAG is expanded before either C or LLVM lowering, so the final kernel traverses data without materializing intermediate arrays. See [the language reference](LANGUAGE-REFERENCE.md#compose-reusable-maps) for restrictions and examples.

- Fully overwritten managed array literals, clones, slices and map outputs skip duplicate zero initialization in the default allocator; allocation metadata, budget and reference counts are unchanged. Public constructors and custom allocator zeroing retain their existing behavior.

- Fully overwritten text slices, replacements, file reads and path joins skip a redundant payload zero fill and write their terminating NUL explicitly. String repetition copies the initialized prefix in exponentially growing, non-overlapping chunks instead of one copy per repetition. Custom allocator initialization and the memory budget remain unchanged.


## Measure on your own machine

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

The earlier measurement receipt is [bench/upgrade-comparison.json](../bench/upgrade-comparison.json). Current local composition, application and C comparison evidence is documented separately in [qualification evidence](QUALIFICATION-EVIDENCE.md#composable-kernel-and-runtime-revision-local-linux-x86-64-evidence).
The previous kernel benchmarks remain historical comparisons against equivalent C
workloads. Cross-platform and live-service qualification is tracked separately
in [tests/qualification.json](../tests/qualification.json).


## Byte-local radix and string specializations

For a radix span whose keys differ only in one byte, emit exact sorted keys from the histogram instead of permuting them. This preserves the other 56 bits, uses bounded stack storage and requires no managed scratch array. A one-byte repeat uses a bulk fill; one-byte-to-one-byte replacement writes each byte once after measuring the input length. No safety or floating-point contract is changed.

Compare a trusted preserved compiler on the same host:

```sh
python3 bench/compare_upgrade.py --before /path/to/old/aevc --after bin/aevc --iterations 5000000 --sort-rows 1000000 --rounds 21 --only u64_sort_byte single_byte_repeat single_byte_replace --json build/byte-optimizations.json
```

These workloads test specific optimizations, not whole-language or C superiority.
