# Runnable tutorial catalog

The catalog has 35 tutorials. Every tutorial page contains real Aevrix source, platform-specific commands, prerequisites and expected outputs. The automatic checker compiles all 35 and runs 23 local examples. The 12 external-service examples require their own authorized endpoints, clients and credentials.


### Language basics and CLI

[Open full tutorial page](Language-Examples)

| Tutorial | Source | Environment |
| --- | --- | --- |
| Hello world | [`examples/tutorials/hello.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/hello.aev) | Local |
| Functions, recursion and range loops | [`examples/tutorials/functions.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/functions.aev) | Local |
| Everyday language features | [`examples/tutorials/modern.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/modern.aev) | Local |
| Interactive terminal input | [`examples/tutorials/interactive.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/interactive.aev) | Local |
| Records and field updates | [`examples/tutorials/records.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/records.aev) | Local |
| Statically specialized generic functions | [`examples/tutorials/generics.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/generics.aev) | Local |
| Recoverable parsing errors | [`examples/tutorials/results.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/results.aev) | Local |
| Asynchronous native compute tasks | [`examples/tutorials/tasks.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/tasks.aev) | Local |
| Command-line arguments | [`examples/tutorials/arguments.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/arguments.aev) | Local |
| Multi-file modules | [`examples/project/main.aev`](https://github.com/pondix/Aevrix/blob/main/examples/project/main.aev) | Local |

### Arrays, numeric processing and files

[Open full tutorial page](Data-Examples)

| Tutorial | Source | Environment |
| --- | --- | --- |
| Array indexing and sorting | [`examples/tutorials/arrays.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/arrays.aev) | Local |
| Typed dictionaries | [`examples/tutorials/dictionaries.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/dictionaries.aev) | Local |
| Vector mathematics | [`examples/tutorials/numerical.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/numerical.aev) | Local |
| Parse structured JSON | [`examples/tutorials/json.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/json.aev) | Local |
| File input and output | [`examples/tutorials/files.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/files.aev) | Local |
| Map across arrays with fused kernels | [`examples/array_pipeline.aev`](https://github.com/pondix/Aevrix/blob/main/examples/array_pipeline.aev) | Local |
| Compose reusable maps into one traversal | [`examples/composed_pipeline.aev`](https://github.com/pondix/Aevrix/blob/main/examples/composed_pipeline.aev) | Local |
| Reduction and native kernel interop | [`examples/hybrid.aev`](https://github.com/pondix/Aevrix/blob/main/examples/hybrid.aev) | Local |

### Databases and SQL

[Open full tutorial page](Database-Examples)

| Tutorial | Source | Environment |
| --- | --- | --- |
| SQLite: transactional order processing | [`examples/database.aev`](https://github.com/pondix/Aevrix/blob/main/examples/database.aev) | Local |
| SQLite transactions | [`examples/transactions.aev`](https://github.com/pondix/Aevrix/blob/main/examples/transactions.aev) | Local |
| SQLite prepared statements and typed parameters | [`examples/prepared.aev`](https://github.com/pondix/Aevrix/blob/main/examples/prepared.aev) | Local |
| MySQL: streaming customer sales | [`examples/tutorials/mysql.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/mysql.aev) | External service |
| MariaDB: grouped revenue and connection reuse | [`examples/tutorials/mariadb.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/mariadb.aev) | External service |
| PostgreSQL: native streaming report | [`examples/tutorials/postgresql.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/postgresql.aev) | External service |
| SQL Server: bound revenue aggregate | [`examples/tutorials/sqlserver.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/sqlserver.aev) | External service |
| Generic ODBC: read-only aggregate | [`examples/tutorials/odbc.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/odbc.aev) | External service |
| Oracle: parameterized revenue calculation | [`examples/tutorials/oracle.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/oracle.aev) | External service |
| ClickHouse: columnar revenue aggregation | [`examples/tutorials/clickhouse.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/clickhouse.aev) | External service |
| MongoDB: count matching documents | [`examples/tutorials/mongodb.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/mongodb.aev) | External service |
| Redis: fetch application metrics in one command | [`examples/tutorials/redis.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/redis.aev) | External service |

### HTTP and web applications

[Open full tutorial page](Web-Examples)

| Tutorial | Source | Environment |
| --- | --- | --- |
| Call a JSON HTTP endpoint | [`examples/tutorials/http.aev`](https://github.com/pondix/Aevrix/blob/main/examples/tutorials/http.aev) | Local |
| Native CGI web application | [`examples/web.aev`](https://github.com/pondix/Aevrix/blob/main/examples/web.aev) | Local |

### AI chat, embeddings and development

[Open full tutorial page](AI-Examples)

| Tutorial | Source | Environment |
| --- | --- | --- |
| Local Ollama chat | [`examples/ai_chat.aev`](https://github.com/pondix/Aevrix/blob/main/examples/ai_chat.aev) | External service |
| Compatible model API | [`examples/ai_compatible.aev`](https://github.com/pondix/Aevrix/blob/main/examples/ai_compatible.aev) | External service |
| Local model embeddings | [`examples/ai_embeddings.aev`](https://github.com/pondix/Aevrix/blob/main/examples/ai_embeddings.aev) | External service |

```sh
python3 examples/check_examples.py
```

---

[Home](Home) · [Examples](Examples-Index) · [Quickstart](Quickstart) · [Release qualification](Release-Qualification) · [Canonical repository reference](https://github.com/pondix/Aevrix/blob/main/docs/EXAMPLES.md)
