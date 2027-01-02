# Aevrix change log

## Database documentation and tutorial refresh

- Replaced trivial connector round trips in public tutorials with reproducible sales-reporting examples, a transactional SQLite workload, and read-only MongoDB/Redis reporting.
- Added explicit schema/data fixtures, expected outputs, vendor placeholder syntax and compile-only/live-test scope.
- Synchronized source-derived Wiki and reference. No compiler or runtime changes.

## Low-cardinality sorting, byte-string operations and fairer benchmarking

- Reconstruct unsigned keys directly from a bounded histogram when all differing bits are confined to one radix byte, skipping random swaps.
- Specialize single-byte repetition and equal-length one-byte replacement; preserve managed allocation and exact byte-string semantics.
- Align the C full-worker dispatch threshold with the platform and worker cap, expose `--c-min-rows` and record it in reports.
- Extend paired runtime measurements with targeted workloads, binary identities and dispersion.


## Composable kernels and runtime performance

- Inline earlier vector-returning kernel expressions into later maps and reductions on both C and LLVM paths; validate shape, types and bounded graph expansion.
- Elide array-index checks only for the induction variable of a range bounded by the same immutable array's length, and for exact literal initialization. Keep all other checks.
- Sort large unsigned arrays with an allocation-free in-place MSD radix partition; retain introsort for small arrays and finite f64.
- Avoid duplicate zeroing for fully overwritten managed text and build repeated strings through logarithmic copy operations.
- Add composition, safe indexing and large-sort regressions, sanitizer coverage, tutorial and same-round paired pipeline/managed-memory measurements.

## Adaptive compute and allocation improvements

- Treat runtime worker counts as caps: preserve the prior conservative dispatch floor for 1–4 workers while allowing higher caps to use fewer workers on medium-size maps, relaxed f64 and compound integer reductions; inexpensive unsigned reductions keep the full-cap threshold. The existing fixed scheduler is retained for caps up to four. For higher caps the Linux pool grows on demand, skips inactive workers and retains synchronous lifetime guarantees.
- Lower eligible ARM64 scalar integer multiply reductions to independent accumulators with exact modulo arithmetic and scalar tails. Expert `--llvm-unroll auto|1|2|4|8` control works on all direct-LLVM hosts; strict floating-point order and lazy payloads are unchanged.
- Avoid redundant zeroing of fresh, completely overwritten managed numeric buffers for array literals, clones, slices and compiled map results. Ordinary array constructors and custom allocator initialization retain their existing contract.
- Add paired allocation measurements, configurable matched benchmark worker caps, adaptive worker and overwrite regressions, and sanitizer coverage of growing/shrinking worker batches. Apple Silicon CI builds the preceding native compiler for same-run paired measurements.

## Build, numeric runtime and SQL improvements

- Select native C/LLVM optimization levels, opt into parallel translation-unit builds, and profile compilation stages without altering application stdout.
- Sort finite floating-point arrays with typed introsort; expose lower and upper insertion bounds for ascending unsigned arrays. Retain finite-value guards under relaxed C compilation, including Clang.
- Extend persistent PostgreSQL, MySQL and MariaDB statements to four text parameters and add explicit begin, commit and rollback helpers with cursor/state checks.
- Add build, numeric and transaction regressions, live-session integration queries, source-manifest verification in CI, and refreshed compiler/SQL/tutorial documentation.

## Windows qualification fixes

- Close and check distributed worker response streams before deleting or reusing their files. This fixes Windows sharing violations during multi-batch map, sum and count operations without changing the wire protocol.
- Use the runtime’s actual LF stdout bytes in paired-program regression fixtures on every target. Verify the stdout hash and reject incorrect CRLF expectations; no newline normalization or relaxed comparisons.

## Target-driven LLVM map tuning and paired performance evidence

- ARM64 auto cached maps leave the vector width and unroll policy to LLVM instead of forcing four logical lanes. ARM64 inbounds element addressing, non-wrapping loop indices and pointer access attributes expose checked leaf contracts to the optimizer; existing x86-64 IR stays unchanged. Explicit widths remain available.
- Qualification can compare a preserved native compiler with the current one and optimized C in identical randomized rounds. Reports retain per-variant samples, median ratios, paired speedup quartiles and matched worker/math variants. Timed outputs are checked independently of Python assertion settings.
- Full array-map output validation computes one reference buffer and compares each complete output, rather than repeating Python arithmetic for every variant. Qualification prints concise benchmark progress; detailed JSON remains in the evidence directory.

## ARM64 kernel and qualification improvements

- LLVM can keep equality-filtered integer payloads lazy when the predicate uses an independent selector array on ARM64.
- Simple ARM64 integer maps use four logical lanes (two NEON vectors), with scalar tails and fallback for general multiplication. Apple ARM64 parallel maps align interior chunk boundaries to 128 bytes.
- Local qualification uses two isolated regression-module processes by default when multiple CPUs are available, reuses the selected compiler, and retains per-workload fastest Aevrix/C timing ratios. Benchmarks remain serial. Leak detection is probed with an intentional leak separately from ASan/UBSan. These target-specific changes require fresh measurements on each target.

## Value types and native SQL

- Generic value records, nested specialization, statically dispatched value classes and checked result propagation.
- Persistent PostgreSQL, MySQL and MariaDB sessions with text parameter binding and forward-only row cursors.
- Configurable native embedder allocation callbacks.


## Compact syntax

- Expression-bodied functions, tasks and kernels using `=>`.
- Default unsigned function parameter and expression result types, with explicit types supported.
- Mutable inferred local declarations using `:=`.
- Exclusive ranges using `start..end` and optional `by step`.
- The same checked native lowering, with legacy forms retained.

## AI development and code review

- Native develop/evolve workflows: write, compiler-check, review, revise, and record an advisory review report.
- Optional reviewer model; bounded calls, strict review verdict protocol and last-checked-draft retention on rejected rewrites.
- Optional trusted-program paired comparison harness: identical release builds, test-case output checks, randomized samples and reproducible JSON measurements.
- Twelve additional regression checks (eight native AI workflow checks and four comparison-harness checks).

## AI coding assistant

- Native autocode, fix and improve commands with bounded compiler-diagnostic repair loops.
- Read-only code review and optimization suggestions, explicit module context and benchmark data.
- In-memory project checking using the standard compiler importer; no model-directed filesystem access, execution or in-place edits.
- Twelve deterministic workflow regression tests covering both model API formats.

## Adaptive native optimization

- Adaptive cache-line-aligned non-temporal stores for large x86-64 maps, with bounded prefix/tail and a publication fence.
- Cache-line-aware parallel map partitions on all supported targets and a bounded reusable Linux worker pool.
- Ordered SIMD strict floating-point reductions; no reassociation or contraction.
- Fuse additive integer reductions modulo 2^64; lazy zero-arm masks and target-selected integer multiply vectorization.
- Benchmark comparisons with previous direct LLVM builds and four new regression tests.

## Direct LLVM and distributed execution

- Native distributed u64 map and single sum/count execution, with bounded chunks, multiple concurrent processes, SSH remote hosts and atomic map output.

- Direct LLVM IR lowering for typed array maps and reductions, with shared expression DAGs, explicit SIMD lanes and scalar tails.
- Native LLVM C API object generation on Linux; Clang IR driver on macOS and Windows.
- Checked C ABI, lazy division control flow and ordered strict floating-point reductions.
- Inspect IR with `emit-ir`; compare LLVM, C-emitted Aevrix and C with paired benchmarks.
- Eight backend regression tests for widths, parity, ABI, odd sizes, strict and relaxed floating point, concurrency and hybrid executable builds.

## Ownership and worker scheduling

- Eliminate redundant retain/release for owned expression transfers.
- Preserve exact-order strict dot reductions while scheduling independent products.
- Synchronous system worker dispatch on macOS and Windows; unchanged POSIX pthread lifecycle.
- Same-round previous-compiler benchmark comparisons and new ownership workloads.

## Statically typed application features

- Native value-copy records with deterministic managed-field ownership.
- Explicit generic function specialization with bounded compile-time expansion.
- Five typed string-key dictionaries, checked lookup, fallback lookup, removal and resizing.
- Nonfatal signed/unsigned parsing, native asynchronous scalar tasks with bounded worker counts and error results.
- Native local project initialization, package vendoring, listing, removal, check, build and run.
- Updated native AI context, extended documentation, examples and Wiki; legacy Python reference supports the earlier syntax subset.

## Everyday programming utilities

- Native one-command compile and run, including program arguments and exit status.
- Checked compound assignments; explicit i64/u64 literals; overflow-safe stepped ranges.
- Type-resolved collection helpers, multi-value print, bounded line input and always-on assertions.
- Updated reference compiler, AI context, language reference, Wiki and tutorial catalog.
- Regression tests for new syntax, ownership, failure paths and CLI behavior.

## General-purpose syntax

- Run statements directly at file scope, after optional function declarations; imported modules remain declaration-only.
- Optional semicolons and control-clause parentheses; omitted void return annotations.
- Numeric array literals, direct array iteration, range(end), else if, and string concatenation with +.
- Preserve statically checked types, existing explicit syntax, managed ownership, and native backend.
- Update the native AI coding prompt, reference parser, tutorials, Wiki and full language reference.

## Windows compatibility

- Identify the native Windows toolchain under emulated command shells and retain the compiled host check.
- Accept LF and CRLF database bridge headers while preserving payload bytes and rejecting malformed or NUL-containing responses.
- Add regression coverage for both response framings and invalid responses.

## Native runtime optimization

- Compile only the runtime units needed by typed builtin calls, with explicit JSON/HTTP transitive dependencies.
- Inline checked unsigned integer division/remainder, bit operations, and call-depth accounting.
- Specialized in-place u64 introsort with bounded recursion, insertion sort for small partitions and heapsort fallback.
- Add deterministic correctness tests, same-host before/after benchmarks, and compiler compatibility checks.

## Cross-platform installation

- Source-only portable distribution; host architecture and release checks prevent reusing incompatible compiler binaries.
- Windows native process launch, explicit shared DLL exports, deterministic DLL unloading in regression tests and benchmarks, and exact smoke output checks.
- Windows ARM64 Clang/MinGW path, ARM64 portable release tuning, and six native target CI jobs.
- Native multi-page static site preview with explicit file allowlist.
- Qualification checks actual compiler target and does not count skipped tests as complete.

## Earlier implementation notes

### Native frontend and AI

- Native C++17 compiler frontend and embedded runtime; no mandatory Python, portable bootstraps for Windows/macOS/Linux.
- 76 new builtin APIs spanning strings, math, checked conversions, arrays, files, system clocks, JSON, native HTTP, chat and embeddings.
- Native AI coding assistant: generate, explain, fix; source drafts type-checked and never executed automatically.
- Docker developer configuration with private Ollama service and model selection. Native local documentation server and full API reference.
- Direct LLVM kernel support was added subsequently; self-hosting is not implemented.

### Native kernel and connector foundations

### Compiler and performance
- Support local project imports with deterministic declaration order, shared project-wide symbols, duplicate import elimination, root containment and resource bounds.
- Add native fused array maps with typed array results, elementwise broadcasting, common-expression reuse and optional multithreaded execution.
- Add AV_OVERLAP and AV_RANGE ABI status codes; preserve zero-length operation semantics and reject mismatched lengths.
- Integrate numeric map results with the general runtime's deterministic managed-array ownership.
- Compare array transformations with equivalent optimized fused and parallel C and two-pass C.

### Runtime
- Add reusable native SQLite statements with connection lifetime retention, typed multi-parameter binding, explicit NULL, row iteration, checked typed column access and reset.
- Reject missing parameters, incorrect state, unsafe value conversions and indexes.
- Expand regression and sanitizer workload to cover statement reuse and map allocations.

### Documentation
- Complete import, map, ABI and prepared-statement reference, examples and measured performance charts.
- Keep the single Apache-2.0 edition and self-hosted, static documentation website.
- The strict release gate requires external target, live database, leak-check and human review evidence before a stable production designation.

See RELEASE-QUALIFICATION.md and tests/qualification.json for actual qualification results.
