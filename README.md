# Aevrix

**Open-source, ahead-of-time compiled, general-purpose systems language.**

Build native applications, command-line tools, data-processing kernels and distributed computations with a compact, statically typed language. Aevrix combines a C11 backend and GCC/Clang with optional direct LLVM kernel generation, integrated AI development, database connectors and native HTTP APIs. Apache-2.0 licensed.

[Developer handbook (GitHub Wiki)](https://github.com/pondix/Aevrix/wiki) · [Language reference](docs/LANGUAGE-REFERENCE.md) · [Examples](docs/EXAMPLES.md) · [AI development](docs/AI-CODING.md) · [Value types and SQL](docs/VALUE-TYPES-AND-SQL.md) · [Build and test evidence](RELEASE-QUALIFICATION.md)

## Simple syntax, native speed

```aevrix
print("Hello, Aevrix!")
```

```aevrix
fn square(x) => x * x

total := 0
for i in 1..6 {
    total += square(i)
}
print("Total:", total)
```

Write statements directly at file scope, use compact expression functions, inferred mutable declarations and half-open ranges. Semicolons, explicit main, and numeric type annotations are optional where documented. Omitted function parameter types and omitted expression-body result types are `u64`; annotate other types explicitly. Checked types and existing explicit syntax remain supported. See [simple syntax](docs/SIMPLE-SYNTAX.md).

## Native application features

```aevrix
struct Product { name: str, price: u64 }

fn twice[T](x: T) -> T { return x + x }

let item = Product("Notebook", 12)
let prices = dict_u64()
prices[item.name] = twice[u64](item.price)
print(prices[item.name])
```

Aevrix provides generic value records, value classes with methods, compile-time generic function specialization, typed string-key dictionaries, recoverable numeric parsing, bounded asynchronous native scalar tasks, and an offline native package manager (`aevc pkg`). See the [advanced language guide](docs/ADVANCED-LANGUAGE.md) for syntax and examples; the Python reference is a legacy comparison implementation.

## Direct LLVM kernel backend

Use `aevc build examples/analytics.aev --backend llvm -o build/analytics.so --release` for native LLVM compute kernels, or `aevc emit-ir examples/analytics.aev -o build/analytics.ll` to inspect the IR. The general-purpose language retains its C11 backend. See the [LLVM backend guide](docs/LLVM-BACKEND.md) for requirements, flags, examples and matched-backend benchmarks.

The direct backend includes adaptive streaming for large x86-64 array maps, cache-line-aware worker partitioning, ordered SIMD floating-point accumulation, target-selected integer vectorization, reusable Linux workers and additive unsigned reduction fusion. Read the backend guide for controls and measured comparisons.

## Composable kernel pipelines

```aevrix
kernel revenue(p: u64[], q: u64[]) -> u64[] => p * q
kernel mask(v: u64[], r: u64[], wanted: u64) -> u64[] => select(r == wanted, v, 0)
kernel total(p: u64[], q: u64[], r: u64[], wanted: u64) -> u64 => sum(mask(revenue(p, q), r, wanted))
```

Compose earlier vector-returning map declarations into one checked native map or reduction. The compiler inlines the element expressions into one traversal without intermediate arrays, using the C11 or direct LLVM backend. See [composition and examples](docs/LANGUAGE-REFERENCE.md#compose-reusable-maps). Large unsigned arrays use in-place radix partitioning with direct histogram reconstruction for byte-local key spans, while indexed loops over an immutable descriptor's exact length can eliminate provably redundant bounds checks.

## Faster development builds

```sh
aevc run examples/stdlib.aev --opt-level 0 --build-jobs 4 --profile-build
aevc build examples/hello.aev -o hello --release --build-jobs 4
```

Choose the C or LLVM optimization level (0–3; default 3), compile independent C translation units in parallel (1–16 jobs; default 1), and get frontend/backend wall-clock timings on stderr. Build jobs are independent of runtime kernel workers. See the [compiler reference](docs/LANGUAGE-REFERENCE.md).

The numeric runtime includes typed in-place floating-point sorting and binary-search insertion bounds for sorted unsigned arrays. Persistent PostgreSQL, MySQL and MariaDB sessions include explicit transactions and up to four bound text parameters; see [native SQL](docs/VALUE-TYPES-AND-SQL.md#persistent-native-sql).

## Adaptive native computation

Workers are now a maximum, not an all-or-nothing reservation. A higher `--threads` cap can use a smaller worker set for medium-sized maps, relaxed f64 and compound integer reductions; inexpensive integer reductions keep their existing full-cap threshold. The LLVM backend automatically separates independent scalar multiply-accumulate chains on ARM64; `--llvm-unroll` permits explicit tuning. Fresh managed array map results and clones avoid redundant initialization while public array constructors remain zero-filled.

Reproduce a matched comparison with a preserved old compiler:

```sh
python3 bench/run.py --backend llvm --workers 8 --rows 1200000 --rounds 21 \
  --before-compiler /path/to/old/aevc --before-backend llvm --json build/paired-workers.json
python3 bench/compare_allocations.py --before /path/to/old/aevc --after bin/aevc \
  --json build/paired-allocations.json
```

See the [LLVM backend guide](docs/LLVM-BACKEND.md) for precise guarantees and tuning limitations.

## Distributed native workers

`aevc cluster build` generates a standalone integer compute worker; `aevc cluster run` partitions array jobs across local processes or authenticated SSH workers. See [distributed compute](docs/DISTRIBUTED-COMPUTE.md) for a complete example and multi-server deployment.

## Build and test evidence

Run `python3 qualify.py` on your own machine (benchmarks are enabled by default). Preserve the previous native compiler before updating and add `--before-compiler /path/to/old/aevc --benchmark-rounds 21` to compare both versions in the same randomized rounds. It reports only your local tests, documentation, sanitizers and C benchmarks. Each report records its own host and test configuration. Global release packaging readiness is a separate command: `python3 qualify.py --production --evidence-dir PATH`. See the [technical release process](release/GA-RELEASE.md) for cross-platform qualification and publication.

## Start here

[Public source repository](https://github.com/pondix/Aevrix).

See [platform release guide](docs/PLATFORMS.md) for all six OS/CPU build paths, prerequisites, and host checks. The universal ZIP never ships a foreign binary in the active bin directory.

Aevrix uses a native C++17 compiler frontend with embedded C runtime sources. Python is not required for normal compilation, standalone applications, native SQLite, native HTTP/AI.

### macOS / Linux

```sh
sh install.sh
export PATH="$PWD/bin:$PATH"
aevc --version
sh smoke.sh
aevc run examples/tutorials/modern.aev --release
aevc build examples/hello.aev -o hello --release
./hello
```

### Windows PowerShell (MinGW-w64 GCC/G++ on PATH)

```powershell
.\install.cmd
$env:Path = "$PWD\bin;$env:Path"
aevc --version
.\smoke.cmd
aevc build examples/hello.aev -o hello.exe --release
.\hello.exe
```

Read [the Markdown documentation](docs/LANGUAGE-REFERENCE.md) directly on GitHub. No login, network dependency, payment or account is required for local compilation. Install a C++17 and C11 toolchain for the one-time bootstrap; the current compiler uses an external GCC/Clang C11 backend to build apps. Python-based QA is optional. The release includes the original Python compiler as a legacy reference for the earlier syntax subset.

### Native AI and expanded libraries

Expanded typed standard-library operations and convenience overloads, including string processing, numerical conversions, math, array algorithms, clocks, files, JSON, HTTP, LLM chat and embeddings. Run `aevc stdlib` to print exact signatures. Optional native libcurl is dynamically loaded when networking is actually used.

```sh
aevc build examples/stdlib.aev --release
./stdlib
export AEVRIX_AI_MODEL='YOUR_INSTALLED_MODEL'
aevc ai develop "Write a CLI that validates JSON" -o validator.aev
aevc ai suggest validator.aev --focus "Improve reliability and performance"
aevc ai evolve validator.aev -o validator-improved.aev
aevc check validator.aev
aevc build validator.aev --release
```

Run Ollama locally, or use a compatible HTTPS model API by configuring AEVRIX_AI_PROVIDER, AEVRIX_AI_ENDPOINT, AEVRIX_AI_MODEL and AEVRIX_AI_API_KEY. The model receives compiler diagnostics and automatically retries invalid code up to three total requests by default. Suggest and improve commands accept explicit source modules and benchmark data. Develop and evolve add bounded reviewer feedback loops, optional second models, and review reports. Drafts are compiler-checked, saved under new names and never run automatically. The opt-in bench/compare_programs.py harness checks equivalent observed outputs and measures paired execution times of reviewed programs. See [AI coding and optimization](docs/AI-CODING.md). For developer containers and application-level AI APIs, see [AI and deployment](docs/AI-AND-DEPLOYMENT.md). Dockerfile and Compose files are supplied for developer environments.

## Learn by building

Start with the [coding examples guide](docs/EXAMPLES.md) and [runnable source catalog](examples/README.md). It covers 34 complete tutorials in simple or explicit syntax: functions, command-line arguments, modules, arrays, numeric work, files, JSON, fused kernels, all database adapters, HTTP, CGI, and AI chat and embeddings. Each includes copy-ready source, macOS/Linux and Windows build commands, expected output and dependencies.

- **Repository:** open [examples/](examples/) for actual `.aev` programs; [wiki/](wiki/) contains the Wiki Markdown source.
- **Documentation:** [coding examples](docs/EXAMPLES.md) and [full reference](docs/LANGUAGE-REFERENCE.md).
- **GitHub Wiki:** extract the separate Wiki ZIP into the root of your GitHub Wiki repository. See [wiki/Home.md](wiki/Home.md).
- **Optional automated tutorial check:** `python3 examples/check_examples.py` compiles the entire catalog and executes the self-contained programs and local HTTP/CGI checks. External database and model examples are compile-only unless you configure those services and run them manually. See [tutorial verification](docs/EXAMPLE-VERIFICATION.md).

## Performance and compatibility

The native runtime optimizes ownership transfers, ordered floating-point dot products and OS-managed parallel scheduling on macOS and Windows. See [native ownership and compute dispatch](docs/PERFORMANCE-REVISION.md) for precise behavior and reproducible comparisons.

Native platform support includes Windows ARM64 bootstrap detection and support for both LF and CRLF database bridge headers. The compiler emits the same checked semantics and now links only the runtime modules required by the typed program. Simple and numeric programs no longer compile unused database, JSON or HTTP code. Native hot-path improvements include checked inline unsigned division/remainder, inline bit operations, inline call-depth accounting, and a type-specialized allocation-free introsort for u64 arrays (bounded recursion and heapsort fallback).

See [compiler optimization measurements](docs/PERFORMANCE-UPGRADE.md) and the reproducible `bench/compare_upgrade.py` benchmark for before/after numbers. No safety checks are disabled.

## Programs and performance

```aevrix
fn square(n) => n * n
print(square(12))
```

Aevrix's optional kernel language fuses data-parallel expressions and reductions; integer kernels can split large arrays across workers, and explicitly relaxed floating-point kernels can also do so. Shared eager expressions are reused. The compiler always checks types and preserves strict floating-point order unless fast math is explicitly selected.

```sh
./aevc check examples/hello.aev
./aevc emit examples/analytics.aev -o build/analytics.c --threads 4
./aevc build examples/hybrid.aev -o build/hybrid --kernels examples/analytics.aev --release
python3 bench/run.py --rows 5000000 --rounds 11 --json build/benchmark.json
```

Use `--lto` for optional link-time optimization, `--sanitize` for a diagnostic build, `--ubsan` for undefined-behavior checks alone, or `--threads N` to choose kernel worker count. `--release` enables up to four kernel workers and x86_64 CPU tuning. ARM64 release uses the generic CPU baseline; `--native` requests CPU-specific optimization. It does not enable fast math. See `bench/result.json` for historical measurements against optimized C. The current C benchmark receipt is in `tests/qualification-benchmarks.json`.

## Projects, kernels and database integration

- Deterministic local multi-file projects: `import "lib/math.aev";` at the beginning of a module. Imports are deduplicated and bounded; escaping the project root and cycles are rejected with source locations.
- Fused native array-returning kernels (`u64[]`, `f64[]`, `bool[]` in the C ABI; numeric arrays in general programs). Large maps use disjoint output chunks and optional workers. The ABI rejects unequal lengths, null nonempty buffers, overlapping input/output, and byte-size overflow.
- Persistent, typed SQLite prepared statements with multiple parameters, explicit NULL, row iteration, reset and automatic lifetime management. The originating connection stays alive until its last statement is released.
- Expanded tests and benchmark coverage: array output is compared with equivalent fused, parallel and two-pass C.

```sh
./aevc build examples/project/main.aev -o build/project
./build/project
./aevc build examples/array_pipeline.aev --kernels examples/maps.aev --threads 4 -o build/pipeline
./build/pipeline
./aevc build examples/prepared.aev -o build/prepared
./build/prepared
```

See the [language reference](docs/LANGUAGE-REFERENCE.md) for complete syntax and API contracts.

## Database connectors

Native dynamic client libraries: SQLite, PostgreSQL, MySQL and MariaDB.
Optional ecosystem adapters: SQL Server, generic ODBC, Oracle, ClickHouse, MongoDB and Redis. These adapters require Python packages and `AEVRIX_DB_BRIDGE` pointing to the absolute path of `runtime/db_bridge.py`. SQLite supports persistent scoped sessions, typed reusable statements, multiple parameters, row iteration, begin/commit/rollback, busy deadlines and deterministic finalization. PostgreSQL, MySQL and MariaDB provide native persistent sessions, parameter binding and low-memory row cursors through the new SQL API. See [native SQL](docs/VALUE-TYPES-AND-SQL.md#persistent-native-sql) for usage and client requirements. Run integration/run.py for live connector checks.

## CGI web application

```sh
./aevc build examples/web.aev -o build/web.cgi
python3 web/serve.py build/web.cgi
```

Open http://127.0.0.1:8080/health. For server deployment use the example Apache CGI configuration or the bounded WSGI adapter. The local adapter `web/serve.py` is development only.

```sh
python3 -m pip install -r requirements-web.txt
export AEVRIX_WEB_PROGRAM="$PWD/build/web.cgi"
waitress-serve --listen=127.0.0.1:8080 --call web.wsgi:from_env
```

An external server, reverse proxy, TLS and deployment policies must be independently qualified.

## Platform support

Build for Linux, macOS and Windows using the native C++17 frontend and a matching GCC or Clang toolchain. The platform-specific release guide covers prerequisites, architecture selection and test commands. Direct LLVM generation is available for typed compute kernels. See the [platform guide](docs/PLATFORMS.md) and [build records](tests/qualification.json).

## Release qualification

```sh
python3 qualify.py --benchmark
python3 qualify.py --production --evidence-dir collected-evidence
python3 integration/run.py --require-all
```

Local test and sanitizer evidence is included. Qualification requires actual target receipts, every advertised live connector, full leak analysis and human review tied to the same core source digest. Unsigned receipts require provenance verification. Refer to `RELEASE-QUALIFICATION.md`.

## Project layout

- `aevc`, `aevc.cmd`: compiler commands
- `native/`: native compiler, project loader, C backend and native AI/docs commands
- `aevrix/`: Python reference implementation and QA utilities (optional)
- `runtime/`: native runtime and optional database bridge
- `examples/`: general, hybrid, SQL and CGI programs
- `tests/`: automated tests
- `bench/`: reproducible comparison with single-thread, hand-fused and parallel C
- `docs/`: full Markdown reference and coding examples
- `wiki/`: complete GitHub Wiki developer handbook; regenerate with `python3 docs/example_catalog.py` and check with `python3 documentation_check.py`
- `web/`: local CGI adapter and Apache configuration

## Language and runtime capabilities

- **Types and abstraction:** generic value records, value classes and statically dispatched methods, explicit generic functions, typed collections and checked result propagation.
- **Native execution:** ahead-of-time C11 output and direct LLVM compute kernels, fused operations, adaptive vectorization and parallel workers.
- **Runtime:** deterministic managed-value cleanup, checked indexing and arithmetic, configurable memory and call-depth limits, native embedder allocation hooks.
- **Data connectivity:** SQLite prepared statements and native persistent PostgreSQL/MySQL/MariaDB sessions with up to four bound text parameters and forward-only streaming cursors; ecosystem database adapters.
- **Application development:** command-line and file operations, native HTTP client, AI model integration through compatible services, external CGI/WSGI deployment, local packages and distributed workers.

See [value types and native SQL](docs/VALUE-TYPES-AND-SQL.md), the [language reference](docs/LANGUAGE-REFERENCE.md), and [measured C comparisons](tests/qualification-benchmarks.json) for examples and exact results.

## License

Apache License 2.0. See LICENSE. 
