# Test, qualification and release process

## What a successful check means

[Qualification run 53346818225](https://github.com/pondix/Aevrix/actions/runs/53346818225) passed eleven executed jobs for `2585a59`: six real OS/CPU combinations and five live integration jobs. The Linux x86-64 suite ran 228 regressions with zero skips, ASan/UBSan and LeakSanitizer; Apple Silicon passed 228 regressions, ASan/UBSan and six C comparisons. Apple toolchain leak detection was unsupported. The tutorial update leaves compiler/runtime unchanged but is separately qualified. The promotion job did not run. See all details and measurements in [Performance evidence](Performance-Evidence).

A successful local run verifies your actual host and configured checks. It is not a global GA approval. Source digests, toolchains and test artifacts are commit-specific.

## Choose the right check

| Command | Purpose |
| --- | --- |
| `python3 verify.py` | Check the packaged source manifest |
| `sh smoke.sh` / `smoke.cmd` | Quick native installation and execution check |
| `python3 examples/check_examples.py` | Compile all 35 tutorials and check 23 local execution outputs |
| `python3 qualify.py` | Full local regression, documentation, sanitizers where available, and C comparison benchmarks |
| `python3 qualify.py --jobs 1 --verbose` | Sequential debugging with full test logs |
| `python3 qualify.py --before-compiler /path/to/old/aevc --benchmark-rounds 21` | Same-host old/new compiler comparison |
| `python3 integration/run.py` | Live tests of explicitly configured endpoints |
| `python3 qualify.py --production --evidence-dir collected-evidence` | Separate readiness assessment across native and live-service evidence |

`--skip-benchmark` or `--skip-sanitizers` produces an intentionally partial local assessment. Windows CI uses `--skip-sanitizers`; Linux x86-64 CI requires `--leak-check`. Use `--portable-benchmark` for portable benchmark flags. Report paths are configurable using `--report`.

## Evidence and release promotion

The [official release process](https://github.com/pondix/Aevrix/blob/main/release/GA-RELEASE.md) binds test artifacts and the human security/performance review to the same core source digest. The guarded promotion step requires matching evidence, review and package verification. Do not synthesize or reuse a receipt for a different source. Read the source [release qualification record](https://github.com/pondix/Aevrix/blob/main/RELEASE-QUALIFICATION.md) and current [CI runs](https://github.com/pondix/Aevrix/actions).

## Tutorial verification scope

The example catalog uses actual source files. A compile-only external-service tutorial is not a live-service claim. The dedicated live CI configurations exercise PostgreSQL, MySQL, MariaDB, Oracle, SQL Server/ODBC, ClickHouse, MongoDB, Redis and local AI as recorded in the workflow. Use isolated test credentials when repeating these checks.

---

[Home](Home) · [Examples](Examples-Index) · [Installation](Installation) · [Performance evidence](Performance-Evidence)
