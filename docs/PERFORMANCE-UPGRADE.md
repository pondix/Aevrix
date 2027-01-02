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
- Integer sorting uses allocation-free introsort with median-of-three Hoare
  partitioning, insertion sort for short spans, smaller-side recursion and
  heapsort fallback. It retains ascending u64 order and worst-case O(n log n)
  time. Finite floating-point sorting uses the corresponding typed introsort.

- Fully overwritten managed array literals, clones, slices and map outputs skip duplicate zero initialization in the default allocator; allocation metadata, budget and reference counts are unchanged. Public constructors and custom allocator zeroing retain their existing behavior.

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

The included measurement receipt is [bench/upgrade-comparison.json](../bench/upgrade-comparison.json).
The previous kernel benchmarks remain historical comparisons against equivalent C
workloads. Cross-platform and live-service qualification is tracked separately
in [tests/qualification.json](../tests/qualification.json).
