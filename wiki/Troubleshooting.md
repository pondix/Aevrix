# Troubleshooting and diagnosis

## Installation and compilation

| Symptom | Action |
| --- | --- |
| `sh: install.sh: No such file or directory` | Enter the extracted source directory containing `install.sh` (often `Aevrix-Complete-Release/github-source`). Run `pwd` and `ls` before building. |
| `aevc: command not found` | Run the installer and `export PATH="$PWD/bin:$PATH"` (macOS/Linux); alternatively use `./aevc`. On Windows add the matching `bin` to PATH. |
| Wrong architecture or executable format | Run `./aevc --host`; install a native toolchain for the selected OS/CPU. Do not reuse a foreign `bin/aevc`. |
| `verify.py` reports a mismatch | Do not edit the manifest to hide an error. Reacquire or synchronize the source snapshot, then retry. |
| Missing LLVM engine | Run `aevc --llvm-info`; install compatible Clang/LLVM or use the default C backend. On macOS try `--llvm-cc cc`. |
| Repeated slow development builds | Use `--opt-level 0 --build-jobs 4 --profile-build` while iterating; profile production builds separately. |

## Runtime and service dependencies

| Symptom | Action |
| --- | --- |
| SQLite or libcurl unavailable | Install the matching library and architecture; set `AEVRIX_SQLITE_LIBRARY` or `AEVRIX_CURL_LIBRARY` to the trusted absolute library path if detection fails. |
| Network SQL client unavailable | Install the matching native libpq or MySQL/MariaDB client. Use the exact connector settings in [database reference](Database-Reference). |
| Optional connector bridge fails | Install `requirements-connectors.txt` in an isolated Python environment and configure `AEVRIX_DB_BRIDGE` with the absolute `runtime/db_bridge.py` path. |
| Query reports an outstanding cursor | End the previous native cursor's scope before sending a new command on the same session. |
| AI request fails | Check provider, endpoint, model availability, HTTP/TLS configuration, and account credentials. Do not commit credentials; use environment variables. |
| Allocation/depth limit exceeded | Inspect managed bytes via `memory_live()` / `memory_peak()`, check input size and recursion, and set appropriate limits only if needed. |
| Doc server port already in use | Use an unused port, e.g. `aevc docs --port 8099 --root PATH`. |

## Qualification and performance

A complete run is deliberately slower than smoke testing: it compiles and exercises hundreds of regressions, validates docs, runs sanitizer fixtures, compiles benchmark variants and performs randomized timing rounds. Inspect streamed progress and per-module timings. To isolate one failure, use `python3 qualify.py --jobs 1 --verbose` and read the complete test log. To measure changes against the prior installed compiler, use the commands in [performance evidence](Performance-Evidence). Do not conclude that a benchmark failure is a speed regression until output equivalence and measurement configuration are confirmed.

## Report an issue with reproducible details

Provide the compiler version, host, toolchain version, minimal source file, exact command and diagnostics, and any relevant sanitized qualification output. Include expected versus actual behavior, not service credentials or private input data.

```sh
aevc --version
aevc --host
aevc --llvm-info
aevc check repro.aev
```

[Open a repository issue](https://github.com/pondix/Aevrix/issues).

---

[Home](Home) · [Examples](Examples-Index) · [Installation](Installation) · [Runtime and safety](Runtime-and-Safety) · [Qualification](Release-Qualification)
