# Native ownership and compute dispatch

The compiler retains the typed language, reference-counted memory budget,
checked indexing, null and length checks, overlap checks, strict integer
semantics, and checked function depth. It changes code generation, not syntax.

## Ownership transfers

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

## Native kernel dispatch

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

## Reproducible measurements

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
