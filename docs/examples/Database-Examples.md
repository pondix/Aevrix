# Databases and SQL

[Back to examples](../EXAMPLES.md)

Run commands from the extracted Aevrix source repository root. Bootstrap once with `sh install.sh` (macOS/Linux) or `.\install.cmd` (Windows PowerShell, with a matching C/C++ toolchain installed). On macOS/Linux: `export PATH="$PWD/bin:$PATH"`; on Windows PowerShell: `$env:Path = "$PWD\bin;$env:Path"`. Make the output directory using `mkdir -p build` or `New-Item -ItemType Directory -Force build`. Windows support remains pending native qualification. Use the actual installed toolchain and optional client libraries from the platform guide. All examples compile without Python; the optional database bridge and development CGI adapter require Python.

For SQL Server, generic ODBC, Oracle, ClickHouse, MongoDB and Redis, first install the optional dependencies:
```sh
python3 -m pip install -r requirements-connectors.txt
export AEVRIX_DB_BRIDGE="$PWD/runtime/db_bridge.py"
```
PowerShell:
```powershell
python -m pip install -r requirements-connectors.txt
$env:AEVRIX_DB_BRIDGE = (Resolve-Path runtime/db_bridge.py).Path
```
Configure only your intended connector's environment variables via a secret manager or shell. Only SQLite has been live-tested in the supplied environment; remote database examples are compilation-checked, not live-certified.

### SQLite persistent file

Requires a loadable SQLite 3.37+ library. Creates a table, inserts a bound string and reads it back. Use a disposable database file.

**Runnable locally with listed prerequisites.**

File: `examples/database.aev`

```aevrix
// Run with a path to a persistent SQLite database as argument 1.
fn main() -> u64 {
    let path = arg(1);
    let affected = db_exec0("sqlite", path, "CREATE TABLE IF NOT EXISTS notes (message TEXT NOT NULL)");
    let inserted = db_exec("sqlite", path, "INSERT INTO notes(message) VALUES (?)", "Hello from Aevrix");
    print_u64(inserted);
    print(db_scalar("sqlite", path, "SELECT message FROM notes WHERE message = ? LIMIT 1", "Hello from Aevrix"));
    return 0;
}
```

**macOS / Linux**

```sh
aevc check examples/database.aev
aevc build examples/database.aev -o build/sqlite --release
./build/sqlite build/example-notes.sqlite
```

**Windows PowerShell**

```powershell
aevc check examples/database.aev
aevc build examples/database.aev -o build/sqlite.exe --release
.\build\sqlite.exe build/example-notes.sqlite
```

**Expected output** (when prerequisites are met):

```text
1
Hello from Aevrix
```


### SQLite transactions

A scoped in-memory connection commits one write and rolls back another. Requires SQLite.

**Runnable locally with listed prerequisites.**

File: `examples/transactions.aev`

```aevrix
// Persistent SQLite connection and deterministic scope cleanup.
fn main() -> void {
    let cx = sqlite_open(":memory:");
    let created = sqlite_exec0(cx, "CREATE TABLE notes (message TEXT NOT NULL)");
    sqlite_begin(cx);
    let inserted = sqlite_exec(cx, "INSERT INTO notes VALUES (?)", "committed");
    sqlite_commit(cx);
    sqlite_begin(cx);
    let discarded = sqlite_exec(cx, "INSERT INTO notes VALUES (?)", "rolled back");
    sqlite_rollback(cx);
    print(sqlite_scalar0(cx, "SELECT COUNT(*) FROM notes"));
    print(sqlite_scalar(cx, "SELECT message FROM notes WHERE message = ?", "committed"));
}
```

**macOS / Linux**

```sh
aevc check examples/transactions.aev
aevc build examples/transactions.aev -o build/transactions --release
./build/transactions
```

**Windows PowerShell**

```powershell
aevc check examples/transactions.aev
aevc build examples/transactions.aev -o build/transactions.exe --release
.\build\transactions.exe
```

**Expected output** (when prerequisites are met):

```text
1
committed
```


### SQLite prepared statements and typed parameters

Bind four parameters, reuse the statement in a transaction, then read the last row. Requires SQLite.

**Runnable locally with listed prerequisites.**

File: `examples/prepared.aev`

```aevrix
fn main() -> u64 {
    let db = sqlite_open(":memory:");
    let created = sqlite_exec0(db, "CREATE TABLE items (id INTEGER, name TEXT, score REAL, note TEXT)");
    sqlite_begin(db);
    let insert = sqlite_prepare(db, "INSERT INTO items VALUES (?, ?, ?, ?)");
    for (i in range(0, 1000)) {
        sqlite_bind_u64(insert, 1, i);
        sqlite_bind_str(insert, 2, concat("item-",to_str(i)));
        sqlite_bind_f64(insert, 3, 1.5);
        sqlite_bind_null(insert, 4);
        let changed = sqlite_execute(insert);
        sqlite_reset(insert);
    }
    sqlite_commit(db);
    let rows = sqlite_prepare(db, "SELECT id, name, score, note FROM items ORDER BY id DESC LIMIT 1");
    if (sqlite_step(rows)) {
        print(sqlite_column_u64(rows, 0));
        print(sqlite_column_str(rows, 1));
        print(sqlite_column_f64(rows, 2));
        print(sqlite_column_is_null(rows, 3));
    }
    return 0;
}
```

**macOS / Linux**

```sh
aevc check examples/prepared.aev
aevc build examples/prepared.aev -o build/prepared --release
./build/prepared
```

**Windows PowerShell**

```powershell
aevc check examples/prepared.aev
aevc build examples/prepared.aev -o build/prepared.exe --release
.\build\prepared.exe
```

**Expected output** (when prerequisites are met):

```text
999
item-999
1.5
true
```


### MySQL: parameterized SELECT

Install the matching native client. Configure APP_DB_NAME, AEVRIX_MYSQL_HOST, AEVRIX_MYSQL_PORT, AEVRIX_MYSQL_USER and AEVRIX_MYSQL_PASSWORD. Use an isolated read-only user; the expected result requires a working server.

**Requires external service; compile-checked, live run not verified.**

File: `examples/tutorials/mysql.aev`

```aevrix
// Supply a database name and native MySQL credentials through the environment.
fn main() -> void {
    print(db_scalar("mysql", env("APP_DB_NAME"), "SELECT ?", "Hello"));
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/mysql.aev
aevc build examples/tutorials/mysql.aev -o build/mysql --release
./build/mysql
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/mysql.aev
aevc build examples/tutorials/mysql.aev -o build/mysql.exe --release
.\build\mysql.exe
```

**Expected output** (when prerequisites are met):

```text
Hello
```


### MariaDB: parameterized SELECT

Uses the same native client settings as MySQL. Point AEVRIX_MYSQL_* and APP_DB_NAME at the MariaDB test server.

**Requires external service; compile-checked, live run not verified.**

File: `examples/tutorials/mariadb.aev`

```aevrix
// MariaDB uses the same AEVRIX_MYSQL_* settings as MySQL.
fn main() -> void {
    print(db_scalar("mariadb", env("APP_DB_NAME"), "SELECT ?", "Hello"));
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/mariadb.aev
aevc build examples/tutorials/mariadb.aev -o build/mariadb --release
./build/mariadb
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/mariadb.aev
aevc build examples/tutorials/mariadb.aev -o build/mariadb.exe --release
.\build\mariadb.exe
```

**Expected output** (when prerequisites are met):

```text
Hello
```


### PostgreSQL: parameterized SELECT

Install libpq and set APP_PG_CONN to a valid libpq connection string for an isolated test server. Configure TLS in the connection and keep credentials outside source.

**Requires external service; compile-checked, live run not verified.**

File: `examples/tutorials/postgresql.aev`

```aevrix
// APP_PG_CONN is a libpq connection string. Never hard-code credentials.
fn main() -> void {
    print(db_scalar("postgres", env("APP_PG_CONN"), "SELECT $1::text", "Hello"));
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/postgresql.aev
aevc build examples/tutorials/postgresql.aev -o build/postgresql --release
./build/postgresql
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/postgresql.aev
aevc build examples/tutorials/postgresql.aev -o build/postgresql.exe --release
.\build\postgresql.exe
```

**Expected output** (when prerequisites are met):

```text
Hello
```


### SQL Server through ODBC

Install the optional database bridge and an appropriate OS ODBC driver. Set APP_ODBC to a valid SQL Server connection string.

**Requires external service; compile-checked, live run not verified.**

File: `examples/tutorials/sqlserver.aev`

```aevrix
fn main() -> void {
    print(db_scalar("sqlserver", env("APP_ODBC"), "SELECT ?", "Hello"));
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/sqlserver.aev
aevc build examples/tutorials/sqlserver.aev -o build/sqlserver --release
./build/sqlserver
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/sqlserver.aev
aevc build examples/tutorials/sqlserver.aev -o build/sqlserver.exe --release
.\build\sqlserver.exe
```

**Expected output** (when prerequisites are met):

```text
Hello
```


### Generic ODBC

Install the optional bridge and the correct ODBC driver, then set APP_ODBC. Adjust the SELECT for databases that require a FROM clause.

**Requires external service; compile-checked, live run not verified.**

File: `examples/tutorials/odbc.aev`

```aevrix
fn main() -> void {
    // This query assumes the DSN supports SELECT without FROM.
    print(db_scalar("odbc", env("APP_ODBC"), "SELECT ?", "Hello"));
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/odbc.aev
aevc build examples/tutorials/odbc.aev -o build/odbc --release
./build/odbc
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/odbc.aev
aevc build examples/tutorials/odbc.aev -o build/odbc.exe --release
.\build\odbc.exe
```

**Expected output** (when prerequisites are met):

```text
Hello
```


### Oracle

Install the optional bridge. Set APP_ORACLE_DSN and securely provide AEVRIX_ORACLE_USER and AEVRIX_ORACLE_PASSWORD.

**Requires external service; compile-checked, live run not verified.**

File: `examples/tutorials/oracle.aev`

```aevrix
fn main() -> void {
    print(db_scalar("oracle", env("APP_ORACLE_DSN"), "SELECT :1 FROM dual", "Hello"));
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/oracle.aev
aevc build examples/tutorials/oracle.aev -o build/oracle --release
./build/oracle
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/oracle.aev
aevc build examples/tutorials/oracle.aev -o build/oracle.exe --release
.\build\oracle.exe
```

**Expected output** (when prerequisites are met):

```text
Hello
```


### ClickHouse

Install the optional bridge. Set APP_CH_URL to the HTTP(S) URL of an isolated ClickHouse database; use TLS and a test account.

**Requires external service; compile-checked, live run not verified.**

File: `examples/tutorials/clickhouse.aev`

```aevrix
fn main() -> void {
    print(db_scalar("clickhouse", env("APP_CH_URL"), "SELECT {p:String}", "Hello"));
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/clickhouse.aev
aevc build examples/tutorials/clickhouse.aev -o build/clickhouse --release
./build/clickhouse
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/clickhouse.aev
aevc build examples/tutorials/clickhouse.aev -o build/clickhouse.exe --release
.\build\clickhouse.exe
```

**Expected output** (when prerequisites are met):

```text
Hello
```


### MongoDB ping

Install the optional bridge. Set APP_MONGO_URI to an authorized MongoDB URI with a default database (database name in URI).

**Requires external service; compile-checked, live run not verified.**

File: `examples/tutorials/mongodb.aev`

```aevrix
fn main() -> void {
    print(db_command("mongodb", env("APP_MONGO_URI"), "{\"ping\":1}"));
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/mongodb.aev
aevc build examples/tutorials/mongodb.aev -o build/mongodb --release
./build/mongodb
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/mongodb.aev
aevc build examples/tutorials/mongodb.aev -o build/mongodb.exe --release
.\build\mongodb.exe
```

**Expected output** (when prerequisites are met):

```text
A JSON document with an ok field indicating success.
```


### Redis ping

Install the optional bridge. Set APP_REDIS_URL to an authorized Redis URL; use the encrypted rediss scheme where required.

**Requires external service; compile-checked, live run not verified.**

File: `examples/tutorials/redis.aev`

```aevrix
fn main() -> void {
    print(db_command("redis", env("APP_REDIS_URL"), "[\"PING\"]"));
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/redis.aev
aevc build examples/tutorials/redis.aev -o build/redis --release
./build/redis
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/redis.aev
aevc build examples/tutorials/redis.aev -o build/redis.exe --release
.\build\redis.exe
```

**Expected output** (when prerequisites are met):

```text
A JSON-encoded successful PING response (driver representation may vary).
```

