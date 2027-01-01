# Runnable Aevrix examples

Run commands from the extracted Aevrix source repository root. Bootstrap once with `sh install.sh` (macOS/Linux) or `.\install.cmd` (Windows PowerShell, with a matching C/C++ toolchain installed). On macOS/Linux: `export PATH="$PWD/bin:$PATH"`; on Windows PowerShell: `$env:Path = "$PWD\bin;$env:Path"`. Make the output directory using `mkdir -p build` or `New-Item -ItemType Directory -Force build`. Windows support remains pending native qualification. Use the actual installed toolchain and optional client libraries from the platform guide. All examples compile without Python; the optional database bridge and development CGI adapter require Python.

Read the [coding examples guide](../docs/EXAMPLES.md) for all complete program listings, exact commands, dependencies and expected output.

| Example | Source |
|---|---|
| Compact syntax | [`tutorials/quick.aev`](tutorials/quick.aev) |
| Hello world | [`tutorials/hello.aev`](tutorials/hello.aev) |
| Functions, recursion and range loops | [`tutorials/functions.aev`](tutorials/functions.aev) |
| Everyday language features | [`tutorials/modern.aev`](tutorials/modern.aev) |
| Interactive terminal input | [`tutorials/interactive.aev`](tutorials/interactive.aev) |
| Records and field updates | [`tutorials/records.aev`](tutorials/records.aev) |
| Statically specialized generic functions | [`tutorials/generics.aev`](tutorials/generics.aev) |
| Recoverable parsing errors | [`tutorials/results.aev`](tutorials/results.aev) |
| Asynchronous native compute tasks | [`tutorials/tasks.aev`](tutorials/tasks.aev) |
| Command-line arguments | [`tutorials/arguments.aev`](tutorials/arguments.aev) |
| Multi-file modules | [`project/main.aev`](project/main.aev) |
| Array indexing and sorting | [`tutorials/arrays.aev`](tutorials/arrays.aev) |
| Typed dictionaries | [`tutorials/dictionaries.aev`](tutorials/dictionaries.aev) |
| Vector mathematics | [`tutorials/numerical.aev`](tutorials/numerical.aev) |
| Parse structured JSON | [`tutorials/json.aev`](tutorials/json.aev) |
| File input and output | [`tutorials/files.aev`](tutorials/files.aev) |
| Map across arrays with fused kernels | [`array_pipeline.aev`](array_pipeline.aev) |
| Reduction and native kernel interop | [`hybrid.aev`](hybrid.aev) |
| SQLite persistent file | [`database.aev`](database.aev) |
| SQLite transactions | [`transactions.aev`](transactions.aev) |
| SQLite prepared statements and typed parameters | [`prepared.aev`](prepared.aev) |
| MySQL: parameterized SELECT | [`tutorials/mysql.aev`](tutorials/mysql.aev) |
| MariaDB: parameterized SELECT | [`tutorials/mariadb.aev`](tutorials/mariadb.aev) |
| PostgreSQL: parameterized SELECT | [`tutorials/postgresql.aev`](tutorials/postgresql.aev) |
| SQL Server through ODBC | [`tutorials/sqlserver.aev`](tutorials/sqlserver.aev) |
| Generic ODBC | [`tutorials/odbc.aev`](tutorials/odbc.aev) |
| Oracle | [`tutorials/oracle.aev`](tutorials/oracle.aev) |
| ClickHouse | [`tutorials/clickhouse.aev`](tutorials/clickhouse.aev) |
| MongoDB ping | [`tutorials/mongodb.aev`](tutorials/mongodb.aev) |
| Redis ping | [`tutorials/redis.aev`](tutorials/redis.aev) |
| Call a JSON HTTP endpoint | [`tutorials/http.aev`](tutorials/http.aev) |
| Native CGI web application | [`web.aev`](web.aev) |
| Local Ollama chat | [`ai_chat.aev`](ai_chat.aev) |
| Compatible model API | [`ai_compatible.aev`](ai_compatible.aev) |
| Local model embeddings | [`ai_embeddings.aev`](ai_embeddings.aev) |

## Value types and native SQL

- [Value classes and generic records](tutorials/value_classes.aev)
- [Streaming PostgreSQL](tutorials/streaming_sql.aev) (configured live service required)
