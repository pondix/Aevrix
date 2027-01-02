#!/usr/bin/env python3
"""Build the Wiki handbook from maintained reference chapters and curated navigation.

Tutorial pages are authored by example_catalog.py; this generator owns the rest.
Run from anywhere: python3 docs/wiki_handbook.py [--check]
"""
from pathlib import Path
import argparse
import re

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / 'docs'
WIKI = ROOT / 'wiki'
GITHUB = 'https://github.com/pondix/Aevrix'

# Internal links target extensionless GitHub Wiki page names; an external source
# link is used for repo-only artifacts. Only explicit Markdown link targets are
# rewritten, never code snippets or code fences.
PAGE_MAP = {
    'ADVANCED-LANGUAGE.md': 'Advanced-Language',
    'AI-AND-DEPLOYMENT.md': 'Web-and-Deployment',
    'AI-CODING.md': 'AI-Coding',
    'DISTRIBUTED-COMPUTE.md': 'Distributed-Compute',
    'DATABASE-FIXTURES.md': 'Database-Examples#database-tutorial-fixture-data',
    'EXAMPLES.md': 'Examples-Index',
    'EXAMPLE-VERIFICATION.md': 'Release-Qualification',
    'LANGUAGE-REFERENCE.md': 'Language-Reference',
    'LLVM-BACKEND.md': 'Performance-Backend',
    'PERFORMANCE-REVISION.md': 'Performance-Optimization',
    'PERFORMANCE-UPGRADE.md': 'Performance-Optimization',
    'PLATFORMS.md': 'Installation',
    'SIMPLE-SYNTAX.md': 'Simple-Syntax',
    'VALUE-TYPES-AND-SQL.md': 'Value-Types-and-SQL',
    'QUALIFICATION-EVIDENCE.md': 'Performance-Evidence',
}

def read(name):
    return (DOCS / name).read_text(encoding='utf-8')

def wiki_markdown(text):
    def target(match):
        name, sep, frag = match.group(1).partition('#')
        if name in PAGE_MAP:
            return '](' + PAGE_MAP[name] + sep + frag + ')'
        if name == 'examples/Database-Examples.md':
            return '](Database-Examples' + sep + frag + ')'
        if name.startswith('../'):
            return '](' + GITHUB + '/blob/main/' + name[3:] + sep + frag + ')'
        return match.group(0)
    # Avoid changing syntax examples, including code blocks with Markdown text.
    chunks = re.split(r'(^```[^\n]*\n.*?^```[ \t]*$)', text, flags=re.M|re.S)
    for i in range(0, len(chunks), 2):
        chunks[i] = re.sub(r'\]\(([^)]+)\)', target, chunks[i])
        chunks[i] = re.sub(r'^</?div\b[^>]*>\s*$', '', chunks[i], flags=re.M)
    return ''.join(chunks).strip() + '\n'


def sections(text):
    """Split level-two Markdown headings outside fenced code."""
    result = {}; title = None; buffer = []; fence = False
    for line in text.splitlines(keepends=True):
        if line.startswith('```'):
            fence = not fence
        if not fence and line.startswith('## '):
            if title is not None: result[title] = ''.join(buffer).strip()
            title = line[3:].strip(); buffer = [line]
        else:
            buffer.append(line)
    if title is not None: result[title] = ''.join(buffer).strip()
    return result

REF = sections(read('LANGUAGE-REFERENCE.md'))
DEPLOY = sections(read('AI-AND-DEPLOYMENT.md'))

def chapter(title, body, related='', source='LANGUAGE-REFERENCE.md'):
    footer = f'\n\n---\n\n[Home](Home) · [Examples](Examples-Index)'
    if related: footer += ' · ' + related
    if source: footer += f' · [Canonical repository reference]({GITHUB}/blob/main/docs/{source})'
    return wiki_markdown(f'# {title}\n\n{body.strip()}{footer}\n')

def ref_chapter(title, *headings, intro='', related=''):
    return chapter(title, intro+'\n\n'+'\n\n'.join(REF[h] for h in headings), related)

def copy_doc(name, related=''):
    # Retain exact technical text; normalize links and add handbook navigation.
    text = read(name).strip()
    return wiki_markdown(text + '\n\n---\n\n[Home](Home) · [Examples](Examples-Index)' + (' · '+related if related else ''))

GROUPS = [
    ('Start here', [('Home','Overview'),('Installation','Install on Linux, macOS or Windows'),('Quickstart','First programs in 10 minutes'),('Examples-Index','Runnable tutorial catalog')]),
    ('Language', [('Simple-Syntax','Compact syntax'),('Language-Reference','Syntax, types and operators'),('Advanced-Language','Records, generics, tasks and packages'),('Value-Types-and-SQL','Value classes, result types and SQL'),('Standard-Library','Standard library reference'),('Projects-and-Packages','Modules, imports and packages'),('Language-Examples','Language tutorials'),('Data-Examples','Data and numeric tutorials')]),
    ('Compiler & performance', [('Compiler-CLI','Compiler CLI and build flags'),('Compiler-Architecture','Compiler architecture'),('Kernels-and-Interop','Kernels and C ABI'),('Performance-Backend','LLVM backend'),('Performance-Optimization','Optimization techniques'),('Performance-Evidence','Benchmark evidence and reproduction'),('Distributed-Compute','Distributed execution')]),
    ('Application development', [('Database-Reference','Database API reference'),('Database-Examples','Database tutorials'),('AI-Coding','AI-assisted development'),('AI-Applications','Native AI and HTTP APIs'),('AI-Examples','AI tutorials'),('Web-and-Deployment','Web, containers and deployment'),('Web-Examples','Web tutorials')]),
    ('Reliability & project', [('Runtime-and-Safety','Runtime and safety contracts'),('Troubleshooting','Troubleshooting'),('Release-Qualification','Testing and release qualification'),('Contributing','Contributing and roadmap')]),
]

def index_links():
    return '\n'.join(f'### {group}\n\n'+'\n'.join(f'- [{label}]({page})' for page,label in pages if page!='Home')+'\n' for group,pages in GROUPS)

def build_pages():
    pages = {}
    pages['Home'] = f'''# Aevrix developer handbook

**Aevrix is an open-source, statically typed, ahead-of-time compiled systems language.** Write native command-line tools, data-processing applications, database clients and typed compute kernels. The native C++17 compiler uses the C11 backend for general programs and optional direct LLVM lowering for compute kernels. No VM or Python interpreter is needed for compiled applications.

[Source repository]({GITHUB}) · [Issues]({GITHUB}/issues) · [Qualification workflows]({GITHUB}/actions) · [Apache-2.0 license]({GITHUB}/blob/main/LICENSE)

## Get started

```sh
git clone https://github.com/pondix/Aevrix.git
cd Aevrix
sh install.sh
export PATH="$PWD/bin:$PATH"
aevc run examples/tutorials/modern.aev --release
```

For Windows, dependencies and architecture selection, see [Installation](Installation). Learn the language in [Quickstart](Quickstart).

```aevrix
fn square(n) => n * n

total := 0
for n in 1..6 {{
    total += square(n)
}}
print(total)
```

Output: `55`.

## Choose your path

| I want to… | Read |
| --- | --- |
| Learn the language from scratch | [Quickstart](Quickstart), [Simple syntax](Simple-Syntax), [examples](Examples-Index) |
| Look up a type, operator or function | [Language reference](Language-Reference), [standard library](Standard-Library) |
| Build a native program or library | [Compiler CLI](Compiler-CLI), [modules and packages](Projects-and-Packages), [C ABI](Kernels-and-Interop) |
| Connect to a database | [Database reference](Database-Reference), [SQL value types](Value-Types-and-SQL), [database examples](Database-Examples) |
| Use AI-assisted coding or build AI apps | [AI coding](AI-Coding), [AI applications](AI-Applications) |
| Tune or compare native performance | [LLVM backend](Performance-Backend), [benchmark evidence](Performance-Evidence) |
| Deploy and debug reliably | [Deployment](Web-and-Deployment), [runtime contracts](Runtime-and-Safety), [troubleshooting](Troubleshooting) |

## What the language supports

| Area | Capability |
| --- | --- |
| Language | Typed functions, records, value classes, explicit generics, arrays, dictionaries, checked result propagation |
| Native execution | C11 general-purpose backend; direct LLVM for typed compute kernels; C ABI libraries |
| Concurrency | Bounded native scalar tasks, parallel kernels, local/SSH compute workers |
| Connectivity | Native SQLite and PostgreSQL/MySQL/MariaDB sessions; other database adapters; HTTP, JSON, compatible LLM APIs |
| Developer tools | Native CLI, offline package vendoring, AI-assisted code generation and checking, benchmark and qualification tools |

## Qualification

All eleven executed jobs passed for compiler revision [2585a59]({GITHUB}/commit/2585a599d2ccfb7fa9dc80bd01ce408692ef9030) in [run 53346818225]({GITHUB}/actions/runs/53346818225), covering six native OS/CPU combinations and five live integration jobs. This tutorial refresh changes examples and documentation, not the compiler or runtime; the refreshed source must have its own CI result. See [measured evidence](Performance-Evidence) and [release qualification](Release-Qualification) for commit-specific scope and the separate formal promotion gate.

## Handbook contents

{index_links()}
'''
    pages['Installation'] = chapter('Installation and platform support', '''## Select your architecture

Clone the public repository or extract the source archive, then run all installation commands from the source root, the directory containing `install.sh`, `install.cmd` and `aevc`.

```sh
git clone https://github.com/pondix/Aevrix.git
cd Aevrix
```

Do not run native installation scripts from the parent directory containing only the ZIP. Install the matching toolchain; the compiler builds for the host by default.

'''+read('PLATFORMS.md').split('\n',1)[1]+'''
## Validate your installation

```sh
./aevc --llvm-info
./aevc stdlib
python3 verify.py
python3 qualify.py
```

The last two commands use Python for release-file verification and automated checks. They are not necessary for normal native compilation. For an update of a Git clone, preserve the old compiler first if you want to measure an upgrade, then `git pull --ff-only` and rebuild. See [Performance evidence](Performance-Evidence) for paired benchmarking on the same host.''', '[Quickstart](Quickstart) · [Troubleshooting](Troubleshooting)', 'PLATFORMS.md')
    pages['Quickstart'] = chapter('Quickstart: from source to executable', '''## 1. Bootstrap and confirm

On macOS/Linux, from the source root:

```sh
sh install.sh
export PATH="$PWD/bin:$PATH"
aevc --version
mkdir -p build
```

On Windows use `install.cmd` and the instructions in [Installation](Installation).

## 2. Write, check, run, build

Create a file `first.aev`:

```aevrix
fn square(n) => n * n
sum_of_squares := 0
for n in 1..6 {
    sum_of_squares += square(n)
}
print("Sum:", sum_of_squares)
```

```sh
aevc check first.aev
aevc run first.aev --release
aevc build first.aev -o build/first --release
./build/first
```

Expected output: `Sum: 55`. The end of the range is exclusive. `check` validates source; `run` compiles and executes; `build` creates a standalone native executable.

## 3. Work with data

```aevrix
let values = [5, 2, 9]
sort(values)
print(values[0], values[2], sum(values))
```

Expected output: `2 9 16`. Arrays are managed, and invalid indexing is checked. `sort` mutates the shared array; use `clone` if an independent copy is required.

## 4. Handle invalid input

```aevrix
let parsed = try_parse_u64("42")
if parsed.ok {
    print(parsed.value)
} else {
    print("Invalid number")
}
```

Expected output: `42`. Checked result records support explicit error paths, rather than implicit exceptions.

## 5. Native kernels

Run the bundled hybrid program and inspect the generated LLVM IR:

```sh
aevc run examples/hybrid.aev --kernels examples/analytics.aev --backend llvm --release
aevc emit-ir examples/analytics.aev -o build/analytics.ll
```

Expected program output: `40`. Direct LLVM requires a compatible LLVM/Clang installation; without that toolchain use default C lowering. See [LLVM backend](Performance-Backend).

## 6. Try an actual database program

```sh
aevc run examples/transactions.aev --release
```

Expected output:

```text
1
committed
```

The example uses a disposable in-memory SQLite session. A compatible SQLite runtime must be available. Learn typed statements and network clients in [Database reference](Database-Reference).

## 7. Learn by example

The full [tutorial catalog](Examples-Index) includes copy-ready source, commands, expected outputs and dependencies. `python3 examples/check_examples.py` checks the complete catalog. Choose [language reference](Language-Reference) when you need exact syntax, and [compiler CLI](Compiler-CLI) for build options.''', '[Language reference](Language-Reference) · [Tutorial catalog](Examples-Index)', None)
    pages['Compiler-CLI'] = ref_chapter('Compiler CLI and build controls', 'Compiler commands', intro='Run the native compiler from PATH after installation. These flags describe native compilation, not a Python interpreter. `--build-jobs` controls compilation parallelism, whereas `--threads` controls runtime kernel workers.', related='[LLVM backend](Performance-Backend) · [Projects and packages](Projects-and-Packages)')
    pages['Compiler-CLI'] = pages['Compiler-CLI'].replace('## Compiler commands', '''## Command categories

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

## Compiler commands''')
    pages['Language-Reference'] = ref_chapter('Language reference: syntax, types and operators','Syntax reference','Types & operators',intro='This chapter is the detailed reference for general-purpose Aevrix syntax. Definitions and declarations precede top-level code. Use the existing native compiler for all current features.',related='[Advanced language](Advanced-Language) · [Standard library](Standard-Library) · [Simple syntax](Simple-Syntax)')
    pages['Advanced-Language'] = copy_doc('ADVANCED-LANGUAGE.md','[Value types and checked results](Value-Types-and-SQL) · [Projects and packages](Projects-and-Packages)')
    pages['Simple-Syntax'] = copy_doc('SIMPLE-SYNTAX.md','[Language reference](Language-Reference)')
    pages['Value-Types-and-SQL'] = copy_doc('VALUE-TYPES-AND-SQL.md','[Database reference](Database-Reference)')
    signatures = read('STDLIB-SIGNATURES.txt').strip().splitlines()
    names = {line.split('(')[0] for line in signatures}
    # Group exact signatures alphabetically for navigation; preserve overloads as
    # separate entries and the spelling of every compiler-supplied signature.
    rows = {}
    for line in sorted(signatures): rows.setdefault(line[0].upper(),[]).append(line)
    sigs = '\n\n'.join('### '+key+'\n\n```text\n'+'\n'.join(vals)+'\n```' for key,vals in rows.items())
    pages['Standard-Library'] = chapter('Standard library API reference', f'''The native API catalog contains {len(signatures)} documented signatures across {len(names)} distinct names, including overloads and convenience aliases. Run `aevc stdlib` to print the exact signatures supported by your installed compiler. This page organizes the reference by purpose and then lists the complete signature catalog.

| Area | Reference |
| --- | --- |
| Text, conversions, arrays, files and JSON | Descriptions below |
| Database sessions and prepared statements | [Database reference](Database-Reference) |
| AI chat, embeddings and HTTP | [AI applications](AI-Applications) |
| Tasks and dictionaries | [Advanced language](Advanced-Language) |

{REF['Standard library']}

{REF['Extended standard library']}

## Complete signature catalog

{ ' · '.join(f'[{key}](#{key.lower()})' for key in rows) }

{sigs}
''','[Language reference](Language-Reference) · [Data examples](Data-Examples)')
    pages['Projects-and-Packages'] = ref_chapter('Projects, modules and native packages','Multi-file projects',intro='Projects use deterministic imports and an explicit, offline vendoring workflow. No remote registry or automatic dependency resolution is required.',related='[Advanced language](Advanced-Language) · [Language examples](Language-Examples)')
    pages['Projects-and-Packages'] = pages['Projects-and-Packages'].replace('\n---\n', '\n\n'+wiki_markdown(sections(read('ADVANCED-LANGUAGE.md'))['Local native package manager'])+'\n---\n',1)
    pages['Kernels-and-Interop'] = ref_chapter('Data-parallel kernels and native C interop','Fused array maps','Data-parallel kernels',intro='Kernel files describe typed array maps and reductions. The compiler emits a validated public C ABI wrapper, and general programs can attach kernel files using `--kernels`. Choose C or direct LLVM; strict math preserves the documented accumulation semantics.',related='[LLVM backend](Performance-Backend) · [Benchmark evidence](Performance-Evidence) · [Distributed compute](Distributed-Compute)')
    pages['Database-Reference'] = ref_chapter('Database connectivity API','Database connectors','SQLite prepared statements',intro='Choose the native driver for managed SQLite, PostgreSQL, MySQL and MariaDB connections. Bridge connectors run through optional Python drivers; they use separate subprocess/client connections for each operation. Use parameter binding, not concatenated SQL. Persistent network sessions support explicit transactions and up to four text parameters; automatic pooling is not implemented. See [native SQL](Value-Types-and-SQL) for cursor lifetimes, null handling and binding rules.',related='[Database examples](Database-Examples) · [Native SQL](Value-Types-and-SQL) · [Troubleshooting](Troubleshooting)')
    pages['AI-Applications'] = ref_chapter('Build applications with native AI, HTTP and JSON','Built-in AI for developers and applications',intro='Compiled applications call local or compatible model services via native HTTP/JSON APIs. This is separate from the `aevc ai` developer workflow. Aevrix does not ship model weights or provide a hosted model service.',related='[AI coding](AI-Coding) · [AI examples](AI-Examples) · [Web and deployment](Web-and-Deployment)')
    pages['AI-Coding'] = copy_doc('AI-CODING.md','[AI applications](AI-Applications)')
    pages['Web-and-Deployment'] = chapter('Web applications and deployment','''Aevrix programs compile to native binaries. Choose a matching server architecture and install only the runtime libraries used by the application. The CGI and WSGI adapters are separate from compiled Aevrix application logic; the local development adapter is not a production HTTP server. The examples include bounded input handling, but deploy with a maintained reverse proxy, authentication and TLS appropriate to your workload.

'''+REF['Web applications']+'\n\n'+DEPLOY['Docker developer workflow'].replace('Docker configuration is supplied but has not been run in the current environment.','The Docker/AI workflow was exercised in the commit-specific qualification runs; inspect [release evidence](Release-Qualification) before deploying a different image or model.')+'\n\n'+DEPLOY['Deploy'],'[Web examples](Web-Examples) · [Runtime and safety](Runtime-and-Safety)','AI-AND-DEPLOYMENT.md')
    # Omit an obsolete historical sanitizer statement specific to the earlier docs environment.
    pages['Runtime-and-Safety'] = ref_chapter('Runtime semantics, diagnostics and resource limits','Stability & diagnostics',intro='The runtime combines deterministic managed-value lifetimes, checked operations and configurable memory/call depth limits. It is not a sandbox or proof of memory safety.',related='[Troubleshooting](Troubleshooting) · [Release qualification](Release-Qualification)')
    pages['Runtime-and-Safety'] = pages['Runtime-and-Safety'].replace('Sanitizer smoke tests passed on Linux with LeakSanitizer disabled for the successful smoke run because this execution environment restricts it.','Linux x86-64 ASan/UBSan and LeakSanitizer passed for the qualified commit identified in [Performance evidence](Performance-Evidence). Windows CI omits sanitizer checks; do not treat those checks as passed.')
    pages['Performance-Backend'] = copy_doc('LLVM-BACKEND.md','[Performance evidence](Performance-Evidence) · [Kernels and interop](Kernels-and-Interop)')
    pages['Performance-Optimization'] = chapter('Performance engineering and optimization','''Benchmark equivalent code before changing a workload; verify outputs before judging speed. General programs and array kernels use different optimizations and have different overheads. The following reference details how each optimization preserves semantics.

'''+re.sub(r'^#{1,5} ', lambda m: '#'+m.group(), read('PERFORMANCE-UPGRADE.md'), flags=re.M)+'\n\n'+re.sub(r'^#{1,5} ', lambda m: '#'+m.group(), read('PERFORMANCE-REVISION.md'), flags=re.M),'[LLVM backend](Performance-Backend) · [Performance evidence](Performance-Evidence)','PERFORMANCE-UPGRADE.md')
    pages['Performance-Evidence'] = copy_doc('QUALIFICATION-EVIDENCE.md','[LLVM backend](Performance-Backend) · [Release qualification](Release-Qualification)')
    pages['Distributed-Compute'] = copy_doc('DISTRIBUTED-COMPUTE.md','[Kernels and interop](Kernels-and-Interop) · [Runtime and safety](Runtime-and-Safety)')
    pages['Compiler-Architecture'] = chapter('Compiler and runtime architecture', '''## Compilation pipeline

```mermaid
flowchart TD
  A[Source files and local modules] --> B[Native C++17 lexer and parser]
  B --> C[Typed AST and static checks]
  C --> D[C11 lowering for general programs]
  C --> E[Kernel fusion and scheduling]
  E --> F[C11 kernel lowering]
  E --> G[Direct LLVM kernel IR and object emission]
  D --> H[Native toolchain and link]
  F --> H
  G --> H
  R[Embedded checked C runtime] --> H
  H --> I[Executable or native shared library]
```

The actual native compiler is implemented in `native/`. The Python implementation in `aevrix/` is the earlier reference frontend; it is not the native compiler's execution path.

## Components and maintenance boundaries

| Component | Responsibility |
| --- | --- |
| [`native/main.cpp`](https://github.com/pondix/Aevrix/blob/main/native/main.cpp) | Entry point, flags, compiler orchestration |
| [`native/general.hpp`](https://github.com/pondix/Aevrix/blob/main/native/general.hpp) | General-language checking and C lowering |
| [`native/kernel.hpp`](https://github.com/pondix/Aevrix/blob/main/native/kernel.hpp) | Kernel lowering, checked ABI wrappers and worker dispatch |
| [`native/llvm_ir.hpp`](https://github.com/pondix/Aevrix/blob/main/native/llvm_ir.hpp) | Typed kernel IR emission |
| [`native/worker_pool.hpp`](https://github.com/pondix/Aevrix/blob/main/native/worker_pool.hpp) | Platform worker dispatch and lifetime controls |
| [`runtime/`](https://github.com/pondix/Aevrix/tree/main/runtime) | Managed values, standard library, database, HTTP, JSON and task APIs |
| [`native/embedded_runtime.hpp`](https://github.com/pondix/Aevrix/blob/main/native/embedded_runtime.hpp) | Embedded runtime source used during native compilation |
| [`tests/`](https://github.com/pondix/Aevrix/tree/main/tests) | Regression tests and evidence |
| [`bench/`](https://github.com/pondix/Aevrix/tree/main/bench) | Independently checked performance harnesses |

## Application boundary

The generated executable contains only the required native runtime modules and depends on a compatible target toolchain/runtime. Optional database/HTTP operations load matching native client libraries or use the explicitly configured bridge. Managed values have deterministic cleanup; task functions do not access the shared managed allocator. Kernels receive checked buffers, use synchronous lifetime guarantees, and can schedule disjoint map chunks. Foreign native code is a trusted boundary.

Explore [runtime semantics](Runtime-and-Safety), [native kernels](Kernels-and-Interop) and [direct LLVM](Performance-Backend) for the corresponding contracts.''','[Compiler CLI](Compiler-CLI) · [Contributing](Contributing)',None)
    pages['Release-Qualification'] = chapter('Test, qualification and release process',f'''## What a successful check means

[Qualification run 53346818225]({GITHUB}/actions/runs/53346818225) passed eleven executed jobs for `2585a59`: six real OS/CPU combinations and five live integration jobs. The Linux x86-64 suite ran 228 regressions with zero skips, ASan/UBSan and LeakSanitizer; Apple Silicon passed 228 regressions, ASan/UBSan and six C comparisons. Apple toolchain leak detection was unsupported. The tutorial update leaves compiler/runtime unchanged but is separately qualified. The promotion job did not run. See all details and measurements in [Performance evidence](Performance-Evidence).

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

The [official release process]({GITHUB}/blob/main/release/GA-RELEASE.md) binds test artifacts and the human security/performance review to the same core source digest. The guarded promotion step requires matching evidence, review and package verification. Do not synthesize or reuse a receipt for a different source. Read the source [release qualification record]({GITHUB}/blob/main/RELEASE-QUALIFICATION.md) and current [CI runs]({GITHUB}/actions).

## Tutorial verification scope

The example catalog uses actual source files. A compile-only external-service tutorial is not a live-service claim. The dedicated live CI configurations exercise PostgreSQL, MySQL, MariaDB, Oracle, SQL Server/ODBC, ClickHouse, MongoDB, Redis and local AI as recorded in the workflow. Use isolated test credentials when repeating these checks.
''','[Installation](Installation) · [Performance evidence](Performance-Evidence)',None)
    pages['Troubleshooting'] = chapter('Troubleshooting and diagnosis', '''## Installation and compilation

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

[Open a repository issue](https://github.com/pondix/Aevrix/issues).''','[Installation](Installation) · [Runtime and safety](Runtime-and-Safety) · [Qualification](Release-Qualification)',None)
    pages['Contributing'] = chapter('Contributing, development and roadmap', '''## Development workflow

1. Start from the public source checkout and a matching native toolchain.
2. Add a minimal regression test demonstrating the bug or new behavior.
3. Implement and review the change, keeping the runtime source and embedded runtime in sync when applicable.
4. Check the source, regenerate reference-derived Wiki pages (`python3 docs/wiki_handbook.py`), and regenerate the source manifest according to the release process.
5. Run smoke, tutorial checks, full qualification and appropriate live-service fixtures.
6. For performance changes, keep the old compiler and compare identical data, math semantics and worker policy. Record improvements and regressions, not only favorable cases.

### Documentation maintenance

The canonical Markdown references live in `docs/`. The Wiki handbook combines maintained reference chapters and curated navigation. Run:

```sh
python3 docs/wiki_handbook.py
python3 docs/wiki_handbook.py --check
python3 documentation_check.py
```

The existing source example catalog owns the generated tutorial listings. Update the actual example sources instead of editing snippets independently; rerun `python3 docs/example_catalog.py` when changing the tutorial catalog.

## Engineering priorities

The project aims to improve native performance, portability and developer ergonomics. Planned capabilities include whole-language direct LLVM code generation, GPU compilation, native async I/O scheduling, remote package registry/version resolution, automatic native database pooling, richer exception handling/ownership analysis, and production-native HTTP serving. These are roadmap items, not currently available features. See [runtime contracts](Runtime-and-Safety) and [release qualification](Release-Qualification) for actual supported behavior.

Use [GitHub issues](https://github.com/pondix/Aevrix/issues) for reproducible bugs and feature proposals. Source is released under [Apache-2.0](https://github.com/pondix/Aevrix/blob/main/LICENSE).''','[Compiler architecture](Compiler-Architecture) · [Release qualification](Release-Qualification)',None)
    # Import the existing executable tutorial catalog rather than invent examples.
    if __package__:
        from .example_catalog import GROUPS as tutorial_groups
    else:
        from example_catalog import GROUPS as tutorial_groups
    rows = []
    for _, label, page, tutorials in tutorial_groups:
        rows += [f'\n### {label}\n\n[Open full tutorial page]({page})\n\n| Tutorial | Source | Environment |\n| --- | --- | --- |']
        for t in tutorials:
            rows.append(f'| {t["title"]} | [`{t["source"]}`]({GITHUB}/blob/main/{t["source"]}) | '+('External service' if t['service'] else 'Local')+' |')
    pages['Examples-Index'] = chapter('Runnable tutorial catalog','''The catalog has 35 tutorials. Every tutorial page contains real Aevrix source, platform-specific commands, prerequisites and expected outputs. The automatic checker compiles all 35 and runs 23 local examples. The 12 external-service examples require their own authorized endpoints, clients and credentials.

'''+'\n'.join(rows)+'\n\n```sh\npython3 examples/check_examples.py\n```','[Quickstart](Quickstart) · [Release qualification](Release-Qualification)', 'EXAMPLES.md')
    pages['_Sidebar'] = '## Aevrix documentation\n\n'+'\n'.join(f'**{name}**\n\n'+'\n'.join(f'- [{label}]({page})' for page,label in group)+'\n' for name,group in GROUPS)
    pages['_Footer'] = f'[Aevrix source]({GITHUB}) · [Report an issue]({GITHUB}/issues) · [Qualification evidence](Performance-Evidence) · Apache-2.0\n'
    return {name+'.md': text.rstrip()+'\n' for name,text in pages.items()}


def generate(check=False):
    expected = build_pages()
    if check:
        mismatches = [name for name,text in expected.items() if not (WIKI/name).is_file() or (WIKI/name).read_text(encoding='utf-8') != text]
        if mismatches:
            raise SystemExit('Wiki handbook requires regeneration: '+', '.join(mismatches))
    else:
        WIKI.mkdir(exist_ok=True)
        for name,text in expected.items(): (WIKI/name).write_text(text, encoding='utf-8', newline='\n')
    print(f'Wiki handbook: {len(expected)} maintained pages '+('verified' if check else 'generated'))

if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');generate(p.parse_args().check)
