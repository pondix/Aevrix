# Aevrix 1.0.0 release qualification

## Status and evidence

This is a source release candidate. Native qualification and formal release promotion are separate.

The preceding source revision [88c1cd5](https://github.com/pondix/Aevrix/commit/88c1cd5acc5e024ccc05fc30a0acf80453946dbc) passed all eleven executed jobs of [qualification run #16](https://github.com/pondix/Aevrix/actions/runs/53257118549). These included:

- Native Linux x86-64 and ARM64, macOS Intel and Apple Silicon, Windows x86-64 and ARM64; 220 regression tests with zero skipped on each target, tutorial checks and LLVM benchmark checks.
- Live PostgreSQL, MySQL, MariaDB, SQL Server/ODBC, Oracle, ClickHouse, MongoDB and Redis connector jobs, and Docker/AI checks.
- Address/undefined behavior and leak sanitizer checks on Linux x86-64. Windows native qualification deliberately skips sanitizer checks.

Those results apply to the preceding commit, not automatically to subsequent changes. Check the [current source's workflow runs](https://github.com/pondix/Aevrix/actions) for fresh qualification evidence. The promotion job did not run in #16; a green native qualification is not formal GA approval.

## Current implementation

The native C++17 frontend supports compact typed application syntax, value records and classes, explicit generic specialization, checked result propagation, managed arrays and strings, bounded scalar tasks, offline packages, and local or authenticated SSH compute workers. Native C11 lowering covers general programs, with optional direct LLVM array kernels. Explicit build optimization, parallel compilation controls and timing diagnostics are available on both paths.

The runtime supplies typed in-place numeric sorting, unsigned binary-search bounds, persistent SQLite prepared statements, native PostgreSQL/MySQL/MariaDB streaming sessions with explicit transaction and parameter APIs, connector adapters, HTTP client APIs and AI development tools. Runtime reference counting, memory budgets and checked indexing are not a formal safety proof or sandbox.

Whole-language direct LLVM code generation, GPU compilation, a general asynchronous I/O scheduler, online registry, automatic native connection pooling, general exception handling, full ownership checking and a production-native HTTP server are not implemented. Web deployment currently uses the documented adapter.

## Reproduce

```sh
python3 verify.py
sh install.sh
sh smoke.sh
python3 examples/check_examples.py
python3 qualify.py
python3 qualify.py --production --evidence-dir collected-evidence
```

On Windows use the matching `install.cmd` and `smoke.cmd` commands. Local qualification defaults to running benchmarks and displays progress and per-module durations. Use `--jobs 1` for sequential regression debugging; build-time `--build-jobs` and runtime `--threads` are independent controls. Run live connector checks only against explicitly configured test endpoints.

Preserve a trusted, same-host previous compiler before installing this source to measure paired performance:

```sh
python3 qualify.py --before-compiler /path/to/old/aevc --benchmark-rounds 21
```

The report records compiler digests, output correctness, median and paired timing ratios, and round dispersion. The full samples are in `build/qualification-benchmarks.json`. Performance changes vary by CPU, data, compiler, optimization level and workload; successful correctness checks do not imply universal superiority.

The production gate requires matching source fingerprints, evidence from all six native targets, required sanitizer and benchmark receipts, live connector and Docker checks, and human security/performance/release review. Receipts are unsigned; release owners must verify provenance and suitability. Do not manufacture evidence or create a review receipt without a genuine review. See [release/GA-RELEASE.md](release/GA-RELEASE.md) for the strict gate and publication process. The private website is outside this public source release.
