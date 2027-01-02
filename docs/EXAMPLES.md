# Coding examples

Run commands from the extracted Aevrix source repository root. Bootstrap once with `sh install.sh` (macOS/Linux) or `.\install.cmd` (Windows PowerShell, with a matching C/C++ toolchain installed). On macOS/Linux: `export PATH="$PWD/bin:$PATH"`; on Windows PowerShell: `$env:Path = "$PWD\bin;$env:Path"`. Make the output directory using `mkdir -p build` or `New-Item -ItemType Directory -Force build`. Windows x86-64 and ARM64 are native CI targets; see the qualification report for commit-specific results. Use the actual installed toolchain and optional client libraries from the platform guide. All examples compile without Python; the optional database bridge and development CGI adapter require Python.

- [Compact syntax quickstart](SIMPLE-SYNTAX.md)
- [Value types and streaming SQL](VALUE-TYPES-AND-SQL.md)
- [Language basics and CLI](examples/Language-Examples.md)
- [Arrays, numeric processing and files](examples/Data-Examples.md)
- [Databases and SQL](examples/Database-Examples.md)
- [HTTP and web applications](examples/Web-Examples.md)
- [AI chat, embeddings and development](examples/AI-Examples.md)

For the ready-to-run source, see [examples/](../examples/). Contributors can run `python3 examples/check_examples.py` to compile the full catalog and run the local examples. The runner does not contact external databases or model providers.
