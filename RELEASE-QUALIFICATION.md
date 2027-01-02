# Aevrix 1.0.0 (GA candidate) release qualification

## Status

The repository is source-only. Qualification validates Markdown examples and the compiler; the optional documentation server is tested using fixtures. The separate commercial website is not a compiler-release gate. The source package itself must pass archive verification before promotion.

Production-targeted release candidate. Do not relabel this build as GA without the missing evidence and review. Work has focused on concrete correctness, deterministic resource lifetime, native performance and deployability.

## Typed application features

- Value-copy records, explicit generic function specializations, memory-budgeted dictionaries, nonfatal parse results, native bounded scalar tasks, and offline package vendoring.
- Expanded native regression and sanitizer coverage. See tests/qualification.json for the corresponding source digest.

## Cross-platform installation

- Native host identity checks, OS/CPU-aware bootstrap, safe source distribution, Windows DLL lifetime and process launch fixes, native multipage preview and six native CI targets.
- Local Linux x86_64: 72 tests passed, zero skipped; address/undefined sanitizer smoke and six runtime benchmark workloads passed. No other OS or architecture was executed in this environment.

## Native frontend

- Native C++17 frontend, embedded runtime and Python-independent compiler, documentation and AI commands.
- 76 new standard-library functions; local HTTP/AI schema tests with a mock service, not a live model.
- Docker configuration for local code assistant and native applications. Docker not executed here.
- Full native compiler suite rerun; direct LLVM kernel generation is now available; self-hosting remains outside the scope.

## Local projects and native kernels

- Local project imports with deterministic deduplication, file and depth limits, cycle detection and project-root containment.
- Fused native array-returning kernels with parallel chunks, strict floating point by default, eager common expression reuse, numeric managed array integration and foreign-buffer checks.
- Reusable SQLite prepared statements with typed multiple parameter binding, checked result access, explicit NULL, reset and independent connection leases.
- New regression tests cover these contracts, including parallel maps and typed SQL failure paths.

## Improvements retained from RC1

- Exact reference-counted strings, arrays and SQLite sessions; compiler-emitted cleanup on scopes, assignment and all control-flow exits.
- Memory-use/peak accounting and bounded call depth. No raw pointer syntax; no cyclic managed types. This does not constitute a formal memory-safety proof or a security sandbox.
- Native checked array subscripting, unsigned range loops, break/continue, defined bitwise operations and explicit signed checks.
- Structural kernel-expression interning and eager common-expression reuse without hoisting lazy branches. Explicitly relaxed floating point can use multicore reduction; strict floating point retains sequential ordering.
- Persistent SQLite sessions, bounded busy waits, transactions and final-reference close/rollback; one-shot SQLite also uses the session implementation.
- Optional connector helper resource deadline and per-operation scratch cleanup.
- Bounded WSGI-native-executable adapter suitable for evaluation behind a maintained WSGI host and reverse proxy.
- Expanded C comparisons: filtered aggregate, moments, integer mixing, strict and relaxed floating-point dot product.
- Regression tests, randomized parser input, managed-lifetime stress, differential checks, concurrent kernels, transaction and web boundary tests.

## Reproduce

```sh
python3 verify.py
python3 test.py
python3 qualify.py
python3 qualify.py --production --evidence-dir collected-evidence
```

The strict gate intentionally exits nonzero while any required evidence is absent. A normal local candidate qualification produces a receipt even when the broader production gate is blocked.

Qualification runs benchmarks by default, prints regression progress and per-module durations, and records fastest Aevrix/C timing ratios per workload. Use `--jobs 1` for sequential debugging; the default is two isolated regression modules on multicore hosts. Benchmark ratios are measured outcomes, not a guarantee of winning every workload.

Run `qualify.py` on each target: Linux x86_64 and arm64; macOS Intel and Apple Silicon; Windows x86_64 and arm64. LeakSanitizer is probed independently by default; use `--leak-check` to require working detection and a clean fixture; if sanitizer tooling is absent, use `--skip-sanitizers` for that platform and provide sanitizer evidence separately. Run the live connector checks with explicitly configured test endpoints; copy the generated receipts into an evidence directory. The supplied CI workflow is a starting point, not pre-executed evidence.

The gate checks that receipt fingerprints match this implementation/test source. Receipts are unsigned; release owners must verify provenance and the appropriateness of each test before approval. A human security/performance/release review receipt must contain the same source_sha256, reviewer identifier, and boolean security_review, performance_review and release_review fields. Do not create a review receipt without actually reviewing the code. Passing the evidence gate is not automatic approval or a warranty.

## Paired performance comparison

Preserve the previous native compiler binary before replacing it. Run `python3 qualify.py --before-compiler /path/to/old/aevc --benchmark-rounds 21` with the newly built compiler. The previous binary must match the host; the report records both compiler digests. Qualification checks correctness and stores median and paired timing ratios, including Q1–Q3 round dispersion, in the local receipt and full samples in `build/qualification-benchmarks.json`. Timing variability and target-specific performance must be reviewed separately; neither a successful benchmark nor an interquartile range proves universal superiority.

## Remaining production limitations

- Actual native Windows, macOS, arm64 and other OS/ABI execution not performed here.
- Only SQLite live integration; PostgreSQL, MySQL, MariaDB and remaining network/bridge connectors require live server testing and TLS/timeout configuration review.
- ASan/UBSan smoke workload; LeakSanitizer disabled on this execution environment because it is restricted. No full coverage or security audit.
- Native executable applications support asynchronous scalar compute tasks and generated parallel kernels. General async I/O and exceptions remain unavailable. Local package vendoring does not provide a remote registry or automatic version resolution. Runtime fatal errors terminate the process; numeric parse and task errors also have explicit try-style result APIs.
- Connection pooling, transactions on network database adapters, multiple bound parameters and streaming result sets are not implemented for network adapters. SQLite prepared statements implement typed multiple parameters and row iteration.
- WSGI adapter local tests are not a production deployment test against a real reverse proxy, external server or sustained production load.
- Performance is measured on synthetic workloads and depends on architecture, optimizer, worker count and workload. Equivalent hand-parallel C is a required comparison; universal superiority is not claimed.
- Name is provisional; trademark/domain availability has not been verified.

The project remains fully open source under Apache-2.0 with no commercial editions.
