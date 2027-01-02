# Aevrix coding examples

Run commands from the extracted Aevrix source repository root. Bootstrap once with `sh install.sh` (macOS/Linux) or `.\install.cmd` (Windows PowerShell, with a matching C/C++ toolchain installed). On macOS/Linux: `export PATH="$PWD/bin:$PATH"`; on Windows PowerShell: `$env:Path = "$PWD\bin;$env:Path"`. Make the output directory using `mkdir -p build` or `New-Item -ItemType Directory -Force build`. Windows x86-64 and ARM64 are native CI targets; see the qualification report for commit-specific results. Use the actual installed toolchain and optional client libraries from the platform guide. All examples compile without Python; the optional database bridge and development CGI adapter require Python.

## Tutorials

- [Simple syntax](Simple-Syntax)
- [Language basics and CLI](Language-Examples)
- [Arrays, numeric processing and files](Data-Examples)
- [Direct LLVM compute backend](Performance-Backend)
- [Distributed compute](Distributed-Compute)
- [Databases and SQL](Database-Examples)
- [HTTP and web applications](Web-Examples)
- [AI chat, embeddings and development](AI-Examples)
- [AI coding and optimization](AI-Coding)

## Getting started

These tutorials use actual source files. Start with the [simple syntax guide](Simple-Syntax), then explore native kernels, databases, and AI development.

## Value types and native SQL

[Value classes, generics, checked results and native SQL](Value-Types-and-SQL) — with runnable code and exact API signatures.
