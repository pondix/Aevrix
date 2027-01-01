# Aevrix 1.0.0 — GA candidate

**Not yet GA.** The performance revisions retain selective runtime linking, checked inline integer operations, inline call-depth accounting and specialized in-place integer sorting. See tests/qualification.json for this source revision’s local qualification. The guarded promotion workflow requires all remaining native platform, live connector, Docker/AI, leak and human review evidence. See release/GA-RELEASE.md and tests/qualification.json.

**Open-source, ahead-of-time compiled, general-purpose systems language.**

Aevrix 1.0.0 (GA candidate) combines a small statically typed general language with optional data-parallel kernels. It generates native executables and C-compatible shared libraries using a C11 backend and GCC/Clang, with optional direct LLVM kernel code generation. There is only one edition; it is licensed under Apache-2.0.

This is a production-targeted release candidate, not a qualified GA release. The supplied strict qualification gate is fail-closed when required external evidence is missing. See the [language reference](docs/LANGUAGE-REFERENCE.md) for complete syntax, commands, databases, benchmarks and deployment information.

## Simple syntax, native speed

```aevrix
print("Hello, Aevrix!")
```

```aevrix
let values = [10, 20, 30]
var total = 0
for value in values {
    total += value
}
print("Total:", total)
```

Syntax revision 3 introduced top-level executable statements, optional semicolons, optional condition parentheses, array literals, direct array iteration, shorter range loops, string concatenation with +, else if, and optional void return annotations. Static typing, native code generation and checked runtime behavior are retained. The existing explicit syntax remains supported, and optimized kernels retain their existing syntax.

Revision 4 adds compound assignments, signed integer literals, typed collection helpers, stepped ranges, multi-value printing, terminal input, assertions and native `aevc run`. The original explicit syntax remains valid.

## Native application features — revision 5

```aevrix
struct Product { name: str, price: u64 }

fn twice[T](x: T) -> T { return x + x }

let item = Product("Notebook", 12)
let prices = dict_u64()
prices[item.name] = twice[u64](item.price)
print(prices[item.name])
```

Revision 5 adds owned value-copy records, compile-time generic function specialization, typed string-key dictionaries, recoverable numeric parsing, bounded asynchronous native scalar tasks, and an offline native package manager (`aevc pkg`). See the [advanced language guide](docs/ADVANCED-LANGUAGE.md) for all syntax and limitations; the Python reference remains at revision 4.

## Direct LLVM kernel backend — revision 8

Use `aevc build examples/analytics.aev --backend llvm -o build/analytics.so --release` for native LLVM compute kernels, or `aevc emit-ir examples/analytics.aev -o build/analytics.ll` to inspect the IR. The general-purpose language retains its C11 backend. See the [LLVM backend guide](docs/LLVM-BACKEND.md) for requirements, flags, examples and matched-backend benchmarks.

Revision 8 introduces adaptive streaming for large x86-64 array maps, cache-line-aware worker partitioning, ordered SIMD floating-point accumulation, target-selected integer vectorization, reusable Linux workers and additive unsigned reduction fusion. Read the backend guide for controls and measured comparisons.

## Distributed native workers

`aevc cluster build` generates a standalone integer compute worker; `aevc cluster run` partitions array jobs across local processes or authenticated SSH workers. See [distributed compute](docs/DISTRIBUTED-COMPUTE.md) for a complete example and multi-server deployment.

## Local checks and official release packaging

Run `python3 qualify.py --benchmark` on your own machine. It reports only your local tests, documentation, sanitizers and C benchmarks. A passing local check is not a request to approve other platforms. Global release packaging readiness is a separate command: `python3 qualify.py --production --evidence-dir PATH`. The official same-run CI workflow and reviewed archive are required for GA promotion.

## Start here

[Public source repository](https://github.com/pondix/Aevrix).

See [platform release guide](docs/PLATFORMS.md) for all six OS/CPU build paths, prerequisites, and host checks. The universal ZIP never ships a foreign binary in the active bin directory.

The candidate uses a native C++17 compiler frontend with embedded C runtime sources. Python is not required for normal compilation, standalone applications, native SQLite, native HTTP/AI.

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

Read [the Markdown documentation](docs/LANGUAGE-REFERENCE.md) directly on GitHub. No login, network dependency, payment or account is required for local compilation. Install a C++17 and C11 toolchain for the one-time bootstrap; the current compiler uses an external GCC/Clang C11 backend to build apps. Python-based QA is optional. The release includes the original Python compiler as a legacy reference through language revision 4 only.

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

Run Ollama locally, or use a compatible HTTPS model API by configuring AEVRIX_AI_PROVIDER, AEVRIX_AI_ENDPOINT, AEVRIX_AI_MODEL and AEVRIX_AI_API_KEY. The model receives compiler diagnostics and automatically retries invalid code up to three total requests by default. Suggest and improve commands accept explicit source modules and benchmark data. Develop and evolve add bounded reviewer feedback loops, optional second models, and review reports. Drafts are compiler-checked, saved under new names and never run automatically. The opt-in bench/compare_programs.py harness checks equivalent observed outputs and measures paired execution times of reviewed programs. See [AI coding and optimization](docs/AI-CODING.md). For developer containers and application-level AI APIs, see [AI and deployment](docs/AI-AND-DEPLOYMENT.md). Dockerfile and Compose files are supplied; actual Docker execution is pending.

## Learn by building

Start with the [coding examples guide](docs/EXAMPLES.md) and [runnable source catalog](examples/README.md). It covers 34 complete tutorials in simple or explicit syntax: functions, command-line arguments, modules, arrays, numeric work, files, JSON, fused kernels, all database adapters, HTTP, CGI, and AI chat and embeddings. Each includes copy-ready source, macOS/Linux and Windows build commands, expected output and dependencies.

- **Repository:** open [examples/](examples/) for actual `.aev` programs; [wiki/](wiki/) contains the Wiki Markdown source.
- **Documentation:** [coding examples](docs/EXAMPLES.md) and [full reference](docs/LANGUAGE-REFERENCE.md).
- **GitHub Wiki:** extract the separate Wiki ZIP into the root of your GitHub Wiki repository. See [wiki/Home.md](wiki/Home.md).
- **Optional automated tutorial check:** `python3 examples/check_examples.py` compiles the entire catalog and executes the self-contained programs and local HTTP/CGI checks. External database and model examples are compile-only unless you configure those services and run them manually. See [tutorial verification](docs/EXAMPLE-VERIFICATION.md).

## Performance and compatibility

Revision 6 improves ownership transfers, ordered floating-point dot products and OS-managed parallel scheduling on macOS and Windows. See [performance revision 6](docs/PERFORMANCE-REVISION.md) for precise behavior and reproducible comparisons.

Revision 2 fixes Windows ARM64 bootstrap detection and accepts both LF and CRLF database bridge headers. The compiler emits the same checked semantics and now links only the runtime modules required by the typed program. Simple and numeric programs no longer compile unused database, JSON or HTTP code. Native hot-path improvements include checked inline unsigned division/remainder, inline bit operations, inline call-depth accounting, and a type-specialized allocation-free introsort for u64 arrays (bounded recursion and heapsort fallback).

See [performance revision measurements](docs/PERFORMANCE-UPGRADE.md) and the reproducible `bench/compare_upgrade.py` benchmark for before/after numbers. No safety checks are disabled.

## Programs and performance

```aevrix
fn square(n: u64) -> u64 { return n * n; }

fn main() -> void {
    print(square(12));
}
```

Aevrix's optional kernel language fuses data-parallel expressions and reductions; integer kernels can split large arrays across workers, and explicitly relaxed floating-point kernels can also do so. Shared eager expressions are reused. The compiler always checks types and preserves strict floating-point order unless fast math is explicitly selected.

```sh
./aevc check examples/hello.aev
./aevc emit examples/analytics.aev -o build/analytics.c --threads 4
./aevc build examples/hybrid.aev -o build/hybrid --kernels examples/analytics.aev --release
python3 bench/run.py --rows 5000000 --rounds 11 --json build/benchmark.json
```

Use `--lto` for optional link-time optimization, `--sanitize` for a diagnostic build, `--ubsan` for undefined-behavior checks alone, or `--threads N` to choose kernel worker count. `--release` enables up to four kernel workers and x86_64 CPU tuning. ARM64 release uses the generic CPU baseline; `--native` requests CPU-specific optimization. It does not enable fast math. See `bench/result.json` for RC4 measurements against optimized C. The current C benchmark receipt is in `tests/qualification-benchmarks.json`.

## New in RC2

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
Optional ecosystem adapters: SQL Server, generic ODBC, Oracle, ClickHouse, MongoDB and Redis. These adapters require Python packages and `AEVRIX_DB_BRIDGE` pointing to the absolute path of `runtime/db_bridge.py`. Only SQLite has been verified against a live database in the supplied environment; it supports persistent scoped sessions, typed reusable statements, multiple parameters, row iteration, begin/commit/rollback, busy deadlines and deterministic finalization. Use integration/run.py for read-only live connector testing and evidence collection. The other adapters require their own integration testing.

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

Linux x86_64 was tested. Windows (MinGW-w64), macOS and POSIX variants have implementation paths but have not yet been executed on those systems. The native C++17 frontend can emit portable C for other toolchains. The full direct LLVM backend and self-hosted compiler remain future work. WebAssembly, iOS and bare-metal are kernel integration targets only, not verified complete standalone environments. See the [platform guide](docs/PLATFORMS.md).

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
- `wiki/`: GitHub Wiki Markdown files
- `web/`: local CGI adapter and Apache configuration

## Scope and known limitations

General functions, loops, recursion, strings, bool, u64 (wrapping), checked i64, f64, u64/f64 arrays, files, CLI, environment and database calls are implemented. Records, explicitly specialized generic functions, typed dictionaries, recoverable parse results, bounded scalar tasks and a local offline package manager are implemented in the native frontend. No classes, generic records, online package registry, full async I/O scheduler, general exceptions, custom allocators, native GPU backend, full ownership checker, direct LLVM backend or production HTTP server yet. Native synchronous HTTP and AI are implemented through libcurl; inference is provided by an external compatible model service. Managed strings, arrays and SQLite session/statement handles use deterministic reference counting with compiler-generated cleanup, a configurable live managed-memory budget (512 MiB default), and a recursion-depth limit. General functions support range loops, direct checked indexing, break/continue and defined u64 bitwise operations. One-shot database operations open a connection per call; persistent SQLite sessions support transactions and reusable typed statements. Other databases do not yet have pooled or persistent sessions, row streaming or multi-parameter binding. Fatal runtime errors terminate the process with a diagnostic; explicitly supported try-style operations return checked results instead; foreign C callers must provide valid pointer ranges and must not mutate arrays during a kernel call.

No performance superiority over all C implementations or all other languages is claimed. Aevrix's fused, parallel code is comparable to optimized C with the same algorithm and worker count; larger gains over materialized or multi-pass C demonstrate the optimization, not an absolute language ceiling.

## License

Apache License 2.0. See LICENSE. Aevrix is a provisional project name; trademark and domain availability have not been verified.
