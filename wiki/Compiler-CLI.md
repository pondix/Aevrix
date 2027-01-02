# Compiler CLI and build controls

Run the native compiler from PATH after installation. These flags describe native compilation, not a Python interpreter. `--build-jobs` controls compilation parallelism, whereas `--threads` controls runtime kernel workers.

## Command categories

| Command | Purpose |
| --- | --- |
| `aevc --host`, `aevc --version`, `aevc --llvm-info` | Identify host, version and LLVM engine |
| `aevc stdlib` | List exact API signatures |
| `aevc check`, `aevc emit`, `aevc emit-ir` | Validate or inspect generated source/IR |
| `aevc build`, `aevc run` | Build and execute native software |
| `aevc pkg --help` | Offline package operations |
| `aevc cluster --help` | Distributed workers |
| `aevc ai --help` | AI coding workflow |
| `aevc docs --port 8098 --root PATH` | Serve an explicit local documentation directory |

## Compiler commands

The `aevc` command is the single entry point. The Windows wrapper `aevc.cmd` takes the same arguments. After the one-time bootstrap use the native binary on PATH; no Python command is required. The source-folder shell/batch wrappers bootstrap the native compiler when missing.


| Command                        | Purpose                                                                                                                                    |
|--------------------------------|--------------------------------------------------------------------------------------------------------------------------------------------|
| `aevc --version`               | Print compiler version.                                                                                                                    |
| `aevc check SOURCE`            | Lex, parse and type-check source. Does not execute it.                                                                                     |
| `aevc emit SOURCE [-o FILE.c]` | Generate C11 source. Kernel modules additionally generate a .h header. The output path is optional; when omitted, it uses the source stem. |
| `aevc run SOURCE [--release] [-- ARGS...]` | Compile and execute a general program natively in a temporary directory, then return its exit status. |
| `aevc pkg init NAME`, `pkg add NAME FILE.aev`, `pkg list`, `pkg check/build/run`, `pkg remove NAME` | Native offline project and vendored local dependency management; see advanced language guide. |
| `aevc build SOURCE -o OUTPUT`  | Compile a function program into an executable, or a kernel-only source into a shared library and C ABI header.                             |



| Option               | Meaning                                                                                                                                                                                           |
|----------------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `--kernels FILE.aev` | Attach a kernel module to a general program. Repeat for multiple modules.                                                                                                                         |
| `--threads N`        | Maximum 1–32 workers for sufficiently large maps, unsigned reductions and relaxed f64 reductions. Higher caps adapt active worker count to input length. Default: 1. Smaller kernels and strict f64 reductions remain sequential. |
| `--release`          | Host CPU optimization and up to four workers unless overridden. Does not relax math or bounds checks.                                                                                             |
| `--native`           | Tune for build-host CPU; resulting program may require the same instruction set.                                                                                                                  |
| `--fast-math`        | Opt in to potentially non-IEEE-preserving floating-point transformations, including multicore f64 reductions if threads are enabled. C runtime finite-value safety checks remain enabled.                                                     |
| `--llvm-unroll auto/1/2/4/8` | Select independent scalar accumulators for eligible integer reductions under the LLVM backend. Auto tunes ARM64; 1 disables manual unrolling. Cannot combine manual unrolling with explicit packed vector widths above 1. |
| `--opt-level 0..3` | Select C/LLVM optimization; default 3. Level 0 is useful for quick development builds. Explicit levels cannot be combined with sanitizer builds (which use level 1). |
| `--build-jobs 1..16` | Parallel compilation of independent C translation units in general programs, including hybrid builds. Default 1; kernel-only single-unit builds are unchanged. Independent of `--threads`. |
| `--profile-build` | Print frontend, backend and total compilation wall-clock milliseconds to stderr; program stdout is unchanged. |
| `--lto`              | Enable link-time optimization, if supported by compiler and linker.                                                                                                                               |
| `--sanitize`         | Address/undefined-behavior diagnostic build, where supported. Not for benchmark results.                                                                                                          |
| `--ubsan`            | Undefined-behavior checks without AddressSanitizer.                                                                                                                                               |
| `--cc COMMAND`       | Select compatible C compiler; otherwise use CC or host default.                                                                                                                                   |
| `--target OS`        | Choose intended OS ABI. Values: host, linux, windows, macos, freebsd, openbsd, netbsd, dragonfly, illumos, android.                                                                               |


    ./aevc run examples/tutorials/modern.aev --release
    ./aevc check examples/hello.aev
    ./aevc build examples/hello.aev -o build/hello --release --lto
    ./aevc emit examples/analytics.aev -o build/analytics.c --threads 4
    ./aevc build examples/hybrid.aev -o build/hybrid --kernels examples/analytics.aev --release
    ./build/hybrid

For .so/.dll/.dylib output, use a kernel source as the input and the extension for your target. Portable C output for a general program requires `runtime/av_runtime.c`, `runtime/av_db.c` and include path `runtime/` when building manually.

---

[Home](Home) · [Examples](Examples-Index) · [LLVM backend](Performance-Backend) · [Projects and packages](Projects-and-Packages) · [Canonical repository reference](https://github.com/pondix/Aevrix/blob/main/docs/LANGUAGE-REFERENCE.md)
