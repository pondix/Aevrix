# Language revision 5

- Native value-copy records with deterministic managed-field ownership.
- Explicit generic function specialization with bounded compile-time expansion.
- Five typed string-key dictionaries, checked lookup, fallback lookup, removal and resizing.
- Nonfatal signed/unsigned parsing, native asynchronous scalar tasks with bounded worker counts and error results.
- Native local project initialization, package vendoring, listing, removal, check, build and run.
- Updated native AI context, extended documentation, examples and Wiki; legacy Python reference stays at revision 4.

# Language revision 4

- Native one-command compile and run, including program arguments and exit status.
- Checked compound assignments; explicit i64/u64 literals; overflow-safe stepped ranges.
- Type-resolved collection helpers, multi-value print, bounded line input and always-on assertions.
- Updated reference compiler, AI context, language reference, Wiki and tutorial catalog.
- Regression tests for new syntax, ownership, failure paths and CLI behavior.

# Syntax revision 3 — simple general-purpose code

- Run statements directly at file scope, after optional function declarations; imported modules remain declaration-only.
- Optional semicolons and control-clause parentheses; omitted void return annotations.
- Numeric array literals, direct array iteration, range(end), else if, and string concatenation with +.
- Preserve statically checked types, existing explicit syntax, managed ownership, and native backend.
- Update the native AI coding prompt, reference parser, tutorials, Wiki and full language reference.

# Performance revision 2 — Windows compatibility

- Identify the native Windows toolchain under emulated command shells and retain the compiled host check.
- Accept LF and CRLF database bridge headers while preserving payload bytes and rejecting malformed or NUL-containing responses.
- Add regression coverage for both response framings and invalid responses.

# Performance revision 1

- Compile only the runtime units needed by typed builtin calls, with explicit JSON/HTTP transitive dependencies.
- Inline checked unsigned integer division/remainder, bit operations, and call-depth accounting.
- Specialized in-place u64 introsort with bounded recursion, insertion sort for small partitions and heapsort fallback.
- Add deterministic correctness tests, same-host before/after benchmarks, and revision-aware launcher checks.

# 1.0.0-rc.4 — cross-platform release hardening

- Source-only portable distribution; host architecture and release checks prevent reusing incompatible compiler binaries.
- Windows native process launch, explicit shared DLL exports, deterministic DLL unloading in regression tests and benchmarks, and exact smoke output checks.
- Windows ARM64 Clang/MinGW path, ARM64 portable release tuning, and six native target CI jobs.
- Native multi-page static site preview with explicit file allowlist.
- Qualification checks actual compiler target and does not count skipped tests as complete.

# Aevrix release notes

## 1.0.0-rc.3

- Native C++17 compiler frontend and embedded runtime; no mandatory Python, portable bootstraps for Windows/macOS/Linux.
- 76 new builtin APIs spanning strings, math, checked conversions, arrays, files, system clocks, JSON, native HTTP, chat and embeddings.
- Native AI coding assistant: generate, explain, fix; source drafts type-checked and never executed automatically.
- Docker developer configuration with private Ollama service and model selection. Native local documentation server and full API reference.
- Direct LLVM backend, self-hosting and production qualification remain unfinished.

## 1.0.0-rc.2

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
