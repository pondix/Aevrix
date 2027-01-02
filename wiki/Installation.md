# Installation and platform support

## Select your architecture

Clone the public repository or extract the source archive, then run all installation commands from the source root, the directory containing `install.sh`, `install.cmd` and `aevc`.

```sh
git clone https://github.com/pondix/Aevrix.git
cd Aevrix
```

Do not run native installation scripts from the parent directory containing only the ZIP. Install the matching toolchain; the compiler builds for the host by default.


The source archive intentionally starts without a host-specific active compiler. Build with the native architecture toolchain.

| OS | CPU | Toolchain |
| --- | --- | --- |
| Linux | x86_64 / ARM64 | GCC or Clang, C11/C++17; SQLite >= 3.37 and libcurl |
| macOS | Intel / Apple Silicon | Apple Command Line Tools; system SQLite >= 3.37 and libcurl |
| Windows | x86_64 | native MinGW-w64 UCRT64 GCC/G++; SQLite >= 3.37 and libcurl |
| Windows | ARM64 | native LLVM/MinGW CLANGARM64 clang/clang++; matching ARM64 SQLite and libcurl |

## Linux/macOS

```sh
sh install.sh
./aevc --host
./aevc --version
sh smoke.sh
./aevc build examples/hello.aev -o hello --release
./hello
```

On Debian/Ubuntu, install the compiler and native SQLite/curl runtime packages if missing: `sudo apt-get install build-essential libsqlite3-0 libcurl4 ca-certificates`. On macOS, install the Command Line Tools with `xcode-select --install` if needed. Run from a native terminal, not a Rosetta x86_64 terminal if you intend to build for Apple Silicon. On ARM64, `--release` retains the generic CPU baseline; explicit `--native` requests CPU-specific optimization. On x86_64, `--release` uses native CPU tuning. Test on the deployment CPU; use regular build and explicit threads for portable executables.

## Windows

Use a native Windows shell of the correct architecture. Install the matching MSYS2 environment (UCRT64 for x64, CLANGARM64 for ARM64) and the packages indicated below. In the corresponding MSYS2 shell:

- x64: `pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-sqlite3 mingw-w64-ucrt-x86_64-curl`
- ARM64: `pacman -S --needed mingw-w64-clang-aarch64-clang mingw-w64-clang-aarch64-sqlite3 mingw-w64-clang-aarch64-curl`

In PowerShell, add the actual toolchain directory to PATH (adjust the install location and architecture). Inspect installed DLL filenames before setting the overrides:

```powershell
$toolchain = 'C:\msys64\ucrt64\bin' # ARM64: C:\msys64\clangarm64\bin
$env:Path = "$toolchain;$env:Path"
$env:AEVRIX_SQLITE_LIBRARY = (Get-ChildItem "$toolchain\*sqlite*.dll" | Select-Object -First 1).FullName
$env:AEVRIX_CURL_LIBRARY = (Get-ChildItem "$toolchain\libcurl*.dll" | Select-Object -First 1).FullName
.\install.cmd
.\aevc.cmd --host
.\smoke.cmd
.\aevc.cmd build examples\hello.aev -o hello.exe --release
.\hello.exe
```

SQLite is required for SQLite tests; curl is required for HTTP/AI tests. DLL overrides must be absolute and architecture-matched; the runtime intentionally avoids a general PATH DLL search. The native compiler and generated executables require a compatible C toolchain/runtime. Optional server/connector adapters may require Python, but compilation does not.

## Actual target qualification

Use Python 3 (optional QA only, not the language). Set `PYTHONUTF8=1` on Windows. Run `python3 qualify.py --benchmark --report build/qualification.json` on macOS/Linux; use `python qualify.py --skip-sanitizers --benchmark --report build/qualification.json` on Windows, where sanitizer support is not assumed. The CI configuration exercises all six native runner architectures, verifies `aevc --host`, smoke, full regression suite, and benchmark correctness; target receipts must be collected from actual runners before claiming those targets verified. No emulated x64 result counts as an ARM64 release.

## Validate your installation

```sh
./aevc --llvm-info
./aevc stdlib
python3 verify.py
python3 qualify.py
```

The last two commands use Python for release-file verification and automated checks. They are not necessary for normal native compilation. For an update of a Git clone, preserve the old compiler first if you want to measure an upgrade, then `git pull --ff-only` and rebuild. See [Performance evidence](Performance-Evidence) for paired benchmarking on the same host.

---

[Home](Home) · [Examples](Examples-Index) · [Quickstart](Quickstart) · [Troubleshooting](Troubleshooting) · [Canonical repository reference](https://github.com/pondix/Aevrix/blob/main/docs/PLATFORMS.md)
