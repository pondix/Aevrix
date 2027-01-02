# Database connectivity API

Choose the native driver for managed SQLite, PostgreSQL, MySQL and MariaDB connections. Bridge connectors run through optional Python drivers; they use separate subprocess/client connections for each operation. Use parameter binding, not concatenated SQL. Persistent network sessions support explicit transactions and up to four text parameters; automatic pooling is not implemented. See [native SQL](Value-Types-and-SQL) for cursor lifetimes, null handling and binding rules.

## Database connectors

Database support is a standard library feature rather than a requirement for using the language. The native adapters load separately installed client libraries; the optional bridge enables broader database compatibility without binding the entire language to Python.


| Database / driver string            | Connection                                                             | Parameter syntax                              | Verification                     |
|-------------------------------------|------------------------------------------------------------------------|-----------------------------------------------|----------------------------------|
| SQLite / sqlite                     | File path; system SQLite library                                       | ?                                             | Live tested                      |
| PostgreSQL / postgres or postgresql | libpq connection string                                                | \$1                                           | Native; prior connector CI passed |
| MySQL / mysql                       | Database name + AEVRIX_MYSQL\_\* environment                           | ?                                             | Native; prior connector CI passed |
| MariaDB / mariadb                   | Same connection settings as MySQL                                      | ?                                             | Native; prior connector CI passed |
| SQL Server / sqlserver              | ODBC connection string; pyodbc and installed driver                    | ?                                             | Bridge; prior connector CI passed         |
| Generic ODBC / odbc                 | DSN or connection string; pyodbc and installed driver                  | ?                                             | Bridge; prior connector CI passed         |
| Oracle / oracle                     | DSN + AEVRIX_ORACLE_USER/PASSWORD; oracledb                            | :1                                            | Bridge; prior connector CI passed         |
| ClickHouse / clickhouse             | HTTP(S) URL with database and optional credentials; clickhouse-connect | {p:String} or %(p)s as appropriate for driver | Bridge; prior connector CI passed         |
| MongoDB / mongodb                   | MongoDB URI with default database; pymongo                             | JSON command object                           | Bridge; prior connector CI passed         |
| Redis / redis                       | Redis URL; redis                                                       | JSON array of command strings                 | Bridge; prior connector CI passed         |


The connector verification column refers to [the completed CI run for compiler revision 2585a59](https://github.com/pondix/Aevrix/actions/runs/53346818225); the new fixture scenarios are compile-checked, not live-certified for every network driver.

### SQL API

    db_exec(driver: str, connection: str, sql: str, parameter: str) -> u64
    db_scalar(driver: str, connection: str, sql: str, parameter: str) -> str
    db_exec0(driver: str, connection: str, sql: str) -> u64
    db_scalar0(driver: str, connection: str, sql: str) -> str
    db_command(driver: str, connection: str, command: str) -> str

Use exec for statements without result sets; use scalar for the first column of the first row. Single SQL parameter is bound as text; use explicit database casting where needed. Affected-row counts are returned when available; the ClickHouse command adapter returns zero because affected-row counts are not exposed. Empty/NULL/binary scalar results fail. Each one-shot db\_\* SQL call opens and closes its own connection. The persistent SQLite prepared API additionally supports multiple typed parameters and row iteration. Use a persistent database file for one-shot SQLite, or the new scoped SQLite session API for in-memory databases and transactions.

### SQLite: transactional order processing

The [complete executable tutorial](https://github.com/pondix/Aevrix/blob/main/examples/database.aev) creates a disposable database, uses a reused typed prepared statement for an atomic batch, rolls back a cancelled update and streams a grouped report. Use a fresh path; the program intentionally fails rather than overwriting an existing fixture table.

    // Use a NEW disposable database file as argument 1 (never a production database).
    let db = sqlite_open(arg(1))
    let created = sqlite_exec0(db, "CREATE TABLE aevrix_demo_orders (order_id INTEGER PRIMARY KEY, customer_id INTEGER NOT NULL, status TEXT NOT NULL, amount_cents INTEGER NOT NULL)")
    let orders = [101, 102, 103, 104]
    let customers = [10, 20, 10, 10]
    let cents = [12000, 6500, 3000, 4500]
    
    // Batch writes in one transaction using a reused typed statement.
    sqlite_begin(db)
    if true {
        let insert = sqlite_prepare(db, "INSERT INTO aevrix_demo_orders VALUES (?, ?, ?, ?)")
        for i in 0..len(orders) {
            var status = "paid"
            if i == 2 { status = "pending" }
            sqlite_bind_u64(insert, 1, orders[i])
            sqlite_bind_u64(insert, 2, customers[i])
            sqlite_bind_str(insert, 3, status)
            sqlite_bind_u64(insert, 4, cents[i])
            assert(sqlite_execute(insert) == 1, "expected one inserted row")
            sqlite_reset(insert)
        }
    }
    sqlite_commit(db)
    
    // Prove that a cancelled update does not affect the committed report.
    sqlite_begin(db)
    let changed = sqlite_exec0(db, "UPDATE aevrix_demo_orders SET amount_cents = 0 WHERE order_id = 101")
    assert(changed == 1, "expected one updated row")
    sqlite_rollback(db)
    
    // Stream the aggregate rows and read typed integer columns.
    if true {
        let report = sqlite_prepare(db, "SELECT customer_id, SUM(amount_cents) FROM aevrix_demo_orders WHERE status = ? GROUP BY customer_id ORDER BY customer_id")
        sqlite_bind_str(report, 1, "paid")
        while sqlite_step(report) {
            print("Customer:", sqlite_column_u64(report, 0), "paid cents:", sqlite_column_u64(report, 1))
        }
    }
    print("Paid order count:", sqlite_scalar(db, "SELECT COUNT(*) FROM aevrix_demo_orders WHERE status = ?", "paid"))

    ./aevc build examples/database.aev -o build/database
    ./build/database build/orders-new.sqlite

Expected report: customer 10 has 16,500 paid cents; customer 20 has 6,500; the paid count is three. See [fixture setup and all connector tutorials](Database-Examples).

### Persistent native client sessions

Use the [native SQL connection and streaming API](Value-Types-and-SQL#persistent-native-sql) with PostgreSQL, MySQL and MariaDB. SQLite has its own persistent statement API below.

### Persistent SQLite sessions and transactions

    fn main() -> void {
        let db = sqlite_open(":memory:");
        let made = sqlite_exec0(db, "CREATE TABLE t(v TEXT)");
        sqlite_begin(db);
        let n = sqlite_exec(db, "INSERT INTO t VALUES (?)", "committed");
        sqlite_commit(db);
        sqlite_begin(db);
        let discarded = sqlite_exec(db, "INSERT INTO t VALUES (?)", "rollback");
        sqlite_rollback(db);
        print(sqlite_scalar0(db, "SELECT COUNT(*) FROM t"));
    }

    ./aevc build examples/transactions.aev -o build/transactions
    ./build/transactions

Session aliases share the same native SQLite connection. The last reference closes it, rolling back a transaction that has not been committed. Scalar queries must be read-only statements and reject empty, NULL or binary results. SQLite session affected counts are total-change deltas, including trigger side effects. `AEVRIX_SQLITE_BUSY_MS` defaults to 5000 and supports 0–300000. The bridge subprocess deadline is controlled by `AEVRIX_DB_TIMEOUT_MS` (default 30000 ms, range 1–300000); this does not set native network-query deadlines.

### MySQL and MariaDB

Install the native client library for the same OS/architecture. Use AEVRIX_MYSQL_LIBRARY for an absolute client-library path if automatic loading cannot find it. Host defaults to 127.0.0.1 and port 3306. Configure secrets outside source.

    export AEVRIX_MYSQL_HOST=127.0.0.1
    export AEVRIX_MYSQL_PORT=3306
    export AEVRIX_MYSQL_USER=app_reader
    export APP_DB_NAME=your_disposable_database
    # Supply AEVRIX_MYSQL_PASSWORD through a secure environment.

Create the [tutorial fixtures](Database-Examples#database-tutorial-fixture-data) first. The example runs a read-only report on a persistent native session:

```aevrix
// Read-only sales reporting. Load the documented demo fixtures in a test database first.
let db = sql_open("mysql", env("APP_DB_NAME"))
sql_begin(db)
if true {
    let report = sql_query(db, "SELECT customer_id, SUM(amount_cents) FROM aevrix_demo_orders WHERE status = ? GROUP BY customer_id ORDER BY customer_id", "paid")
    while sql_step(report) {
        if !sql_is_null(report, 1) {
            print("Customer:", sql_text(report, 0), "paid cents:", sql_text(report, 1))
        }
    }
}
print("Paid order count:", sql_scalar(db, "SELECT COUNT(*) FROM aevrix_demo_orders WHERE status = ?", "paid"))
sql_commit(db)
```

Use the driver name "mariadb" for MariaDB. The server prepares the SQL, and separate parameter values are transported as hex-encoded text, not concatenated into user SQL. Server/client TLS policies still need explicit deployment verification; the adapter does not expose a complete TLS configuration surface.

### PostgreSQL

Use libpq with a trusted DSN in APP_PG_CONN (or the specific variable used by your application). PostgreSQL uses numbered placeholders:

```aevrix
// Read-only sales reporting. Load the documented demo fixtures in a test database first.
let db = sql_open("postgres", env("APP_PG_CONN"))
sql_begin(db)
if true {
    let report = sql_query(db, "SELECT customer_id, SUM(amount_cents) FROM aevrix_demo_orders WHERE status = $1 GROUP BY customer_id ORDER BY customer_id", "paid")
    while sql_step(report) {
        if !sql_is_null(report, 1) {
            print("Customer:", sql_text(report, 0), "paid cents:", sql_text(report, 1))
        }
    }
}
print("Paid order count:", sql_scalar(db, "SELECT COUNT(*) FROM aevrix_demo_orders WHERE status = $1", "paid"))
sql_commit(db)
```

The cursor's scope ends before issuing the scalar query on the same connection. Optionally point AEVRIX_POSTGRES_LIBRARY at the installed native client. Keep credentials outside source.

### Additional databases (optional drivers)

    python3 -m pip install -r requirements-connectors.txt
    export AEVRIX_DB_BRIDGE="$PWD/runtime/db_bridge.py"
    # Optional: set AEVRIX_PYTHON to the absolute path of your Python interpreter.

On PowerShell use `$env:AEVRIX_DB_BRIDGE = (Resolve-Path runtime/db_bridge.py).Path`. Install only the required driver if you prefer. SQL Server and ODBC additionally require the OS-level ODBC driver; Oracle uses environment-supplied credentials. Load the documented fixtures and select the correct dialect and connection:

```aevrix
// Read-only report against the documented fixture table.
let total = db_scalar("sqlserver", env("APP_ODBC"), "SELECT COALESCE(SUM(amount_cents), 0) FROM aevrix_demo_orders WHERE status = ?", "paid")
print("Paid revenue cents:", total)
```

```aevrix
// Read-only report against the documented fixture table.
let total = db_scalar("oracle", env("APP_ORACLE_DSN"), "SELECT COALESCE(SUM(amount_cents), 0) FROM aevrix_demo_orders WHERE status = :1", "paid")
print("Paid revenue cents:", total)
```

```aevrix
// Read-only report against the documented fixture table.
let total = db_scalar("clickhouse", env("APP_CH_URL"), "SELECT COALESCE(SUM(amount_cents), 0) FROM aevrix_demo_orders WHERE status = {p:String}", "paid")
print("Paid revenue cents:", total)
```

MongoDB and Redis use JSON command objects/arrays rather than SQL:

```aevrix
// Read-only count of paid orders in the documented MongoDB fixture collection.
let result = db_command("mongodb", env("APP_MONGO_URI"), "{\"count\":\"aevrix_demo_orders\",\"query\":{\"status\":\"paid\"}}")
print(result)
```

```aevrix
// Read-only bulk fetch of two metrics populated by the documented Redis fixture.
let result = db_command("redis", env("APP_REDIS_URL"), "[\"MGET\",\"aevrix:demo:orders:paid\",\"aevrix:demo:revenue:cents\"]")
print(result)
```


The one-shot adapters shown here open a connection per call; SQLite supports typed persistent prepared statements, and PostgreSQL, MySQL and MariaDB support the [native SQL connection and streaming API](Value-Types-and-SQL#persistent-native-sql). Bridge operations run a subprocess and client connection per call. Use trusted query templates and parameters; never execute arbitrary SQL or database commands supplied by public web users. Consult the commit-specific live-service evidence. Configure appropriate client deadlines, TLS, credentials and failure-path tests for your deployment. For meaningful scenario tests, use the [complete database tutorials and fixtures](Database-Examples).


### Live connector qualification

Configure isolated read-only test endpoints as described in `integration/README.md`, then execute:

    python3 integration/run.py
    python3 integration/run.py --require postgres mysql mariadb
    python3 integration/run.py --require-all

Missing endpoints are NOT RUN, never passes. Remote tests use SELECT/PING only, save sanitized evidence, and never print credentials.

## SQLite prepared statements

Prepare once, bind multiple typed parameters, execute or iterate rows, then reset before reuse. Statements retain their original connection; aliases share statement state. Releasing the last reference finalizes it. This API is SQLite-only and is independent of one-shot connectors.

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

    ./aevc build examples/prepared.aev -o build/prepared
    ./build/prepared
    # 999
    # item-999
    # 1.5
    # true

### Complete statement API


| Command / signature                                        | Behavior                                                                                       |
|------------------------------------------------------------|------------------------------------------------------------------------------------------------|
| `sqlite_prepare(db: sqlite, sql: str) -> stmt`             | Prepare exactly one SQL statement; returned handle owns a connection reference.                |
| `sqlite_bind_str(s: stmt, index: u64, value: str) -> void` | Copy text into SQLite; source string may expire immediately.                                   |
| `sqlite_bind_i64(s: stmt, index: u64, value: i64) -> void` | Bind a signed 64-bit integer.                                                                  |
| `sqlite_bind_u64(s: stmt, index: u64, value: u64) -> void` | Bind an unsigned value up to 2^63−1. Larger values fail.                                       |
| `sqlite_bind_f64(s: stmt, index: u64, value: f64) -> void` | Bind finite floating-point values.                                                             |
| `sqlite_bind_null(s: stmt, index: u64) -> void`            | Explicitly bind SQL NULL.                                                                      |
| `sqlite_execute(s: stmt) -> u64`                           | Execute a non-row statement and return the total-change delta, including trigger side effects. |
| `sqlite_step(s: stmt) -> bool`                             | True for an available row; false when complete. Reset is required after completion.            |
| `sqlite_column_count(s: stmt) -> u64`                      | Number of columns in the result.                                                               |
| `sqlite_column_is_null(s: stmt, index: u64) -> bool`       | Check for NULL in the current row.                                                             |
| `sqlite_column_str(s: stmt, index: u64) -> str`            | Copy a TEXT result; other storage classes fail. Embedded NUL is unsupported.                   |
| `sqlite_column_i64(s: stmt, index: u64) -> i64`            | Read an INTEGER result.                                                                        |
| `sqlite_column_u64(s: stmt, index: u64) -> u64`            | Read a nonnegative INTEGER result.                                                             |
| `sqlite_column_f64(s: stmt, index: u64) -> f64`            | Read INTEGER or REAL as f64; large integers can lose precision.                                |
| `sqlite_reset(s: stmt) -> void`                            | Reset cursor and clear all bindings. Bind again before executing.                              |


Parameter indexes are 1-based, result indexes 0-based. Bind every parameter explicitly; use contiguous parameters (ordinary ? placeholders recommended). The runtime rejects wrong indexes, missing bindings, binding while stepping, invalid result types, multiple SQL statements, and access without a current row. A prepared statement has at most 32,766 parameter slots; SQL and text arguments are bounded to 16 MiB. Use transactions for bulk writes. Errors terminate the program and finalize owned statements. The API does not expose BLOB values or asynchronous execution.

---

[Home](Home) · [Examples](Examples-Index) · [Database examples](Database-Examples) · [Native SQL](Value-Types-and-SQL) · [Troubleshooting](Troubleshooting) · [Canonical repository reference](https://github.com/pondix/Aevrix/blob/main/docs/LANGUAGE-REFERENCE.md)
