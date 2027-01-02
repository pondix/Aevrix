# Aevrix developer handbook

**Aevrix is an open-source, statically typed, ahead-of-time compiled systems language.** Write native command-line tools, data-processing applications, database clients and typed compute kernels. The native C++17 compiler uses the C11 backend for general programs and optional direct LLVM lowering for compute kernels. No VM or Python interpreter is needed for compiled applications.

[Source repository](https://github.com/pondix/Aevrix) · [Issues](https://github.com/pondix/Aevrix/issues) · [Qualification workflows](https://github.com/pondix/Aevrix/actions) · [Apache-2.0 license](https://github.com/pondix/Aevrix/blob/main/LICENSE)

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
for n in 1..6 {
    total += square(n)
}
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

All eleven executed jobs passed for compiler revision [2585a59](https://github.com/pondix/Aevrix/commit/2585a599d2ccfb7fa9dc80bd01ce408692ef9030) in [run 53346818225](https://github.com/pondix/Aevrix/actions/runs/53346818225), covering six native OS/CPU combinations and five live integration jobs. This tutorial refresh changes examples and documentation, not the compiler or runtime; the refreshed source must have its own CI result. See [measured evidence](Performance-Evidence) and [release qualification](Release-Qualification) for commit-specific scope and the separate formal promotion gate.

## Handbook contents

### Start here

- [Install on Linux, macOS or Windows](Installation)
- [First programs in 10 minutes](Quickstart)
- [Runnable tutorial catalog](Examples-Index)

### Language

- [Compact syntax](Simple-Syntax)
- [Syntax, types and operators](Language-Reference)
- [Records, generics, tasks and packages](Advanced-Language)
- [Value classes, result types and SQL](Value-Types-and-SQL)
- [Standard library reference](Standard-Library)
- [Modules, imports and packages](Projects-and-Packages)
- [Language tutorials](Language-Examples)
- [Data and numeric tutorials](Data-Examples)

### Compiler & performance

- [Compiler CLI and build flags](Compiler-CLI)
- [Compiler architecture](Compiler-Architecture)
- [Kernels and C ABI](Kernels-and-Interop)
- [LLVM backend](Performance-Backend)
- [Optimization techniques](Performance-Optimization)
- [Benchmark evidence and reproduction](Performance-Evidence)
- [Distributed execution](Distributed-Compute)

### Application development

- [Database API reference](Database-Reference)
- [Database tutorials](Database-Examples)
- [AI-assisted development](AI-Coding)
- [Native AI and HTTP APIs](AI-Applications)
- [AI tutorials](AI-Examples)
- [Web, containers and deployment](Web-and-Deployment)
- [Web tutorials](Web-Examples)

### Reliability & project

- [Runtime and safety contracts](Runtime-and-Safety)
- [Troubleshooting](Troubleshooting)
- [Testing and release qualification](Release-Qualification)
- [Contributing and roadmap](Contributing)
