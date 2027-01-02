# Databases and SQL

[Back to examples](../EXAMPLES.md)

Run commands from the extracted Aevrix source repository root. Bootstrap once with `sh install.sh` (macOS/Linux) or `.\install.cmd` (Windows PowerShell, with a matching C/C++ toolchain installed). On macOS/Linux: `export PATH="$PWD/bin:$PATH"`; on Windows PowerShell: `$env:Path = "$PWD\bin;$env:Path"`. Make the output directory using `mkdir -p build` or `New-Item -ItemType Directory -Force build`. Windows x86-64 and ARM64 are native CI targets; see the qualification report for commit-specific results. Use the actual installed toolchain and optional client libraries from the platform guide. All examples compile without Python; the optional database bridge and development CGI adapter require Python.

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
Configure only your intended connector's environment variables via a secret manager or shell. The release workflow tests dedicated live PostgreSQL, MySQL, MariaDB, SQL Server, ODBC, Oracle, ClickHouse, MongoDB and Redis services. Tutorial source checks and live integration checks are separate; use the qualification report for commit-specific evidence.

### Database tutorial fixture data

Use a **new disposable database/schema and a dedicated test account**. The sample applications only read the network fixtures; the SQLite example creates and writes its own new local file. Do not initialize these fixtures against production databases.

The sample dataset contains four orders. Money is stored as integer cents to avoid floating-point rounding in financial reports.

| Order | Customer | Status | Amount (cents) |
| --- | --- | --- | ---: |
| 101 | 10 | paid | 12000 |
| 102 | 20 | paid | 6500 |
| 103 | 10 | pending | 3000 |
| 104 | 10 | paid | 4500 |

Use the following SQL in the intended empty MySQL, MariaDB, PostgreSQL, SQL Server, Oracle or compatible ODBC database/schema. The statements intentionally do not drop or overwrite existing tables:

```sql
CREATE TABLE aevrix_demo_orders (
    order_id INTEGER PRIMARY KEY,
    customer_id INTEGER NOT NULL,
    status VARCHAR(20) NOT NULL,
    amount_cents INTEGER NOT NULL
);
INSERT INTO aevrix_demo_orders VALUES (101, 10, 'paid', 12000);
INSERT INTO aevrix_demo_orders VALUES (102, 20, 'paid', 6500);
INSERT INTO aevrix_demo_orders VALUES (103, 10, 'pending', 3000);
INSERT INTO aevrix_demo_orders VALUES (104, 10, 'paid', 4500);
```

Commit the fixture inserts if your client is not in autocommit mode (including Oracle sessions). Do not issue a standalone COMMIT on SQL Server unless a transaction is active. Generic ODBC assumes a SQL database accepting this schema and bound text parameters.

For ClickHouse, create the fixture with its native table engine:

```sql
CREATE TABLE aevrix_demo_orders (
    order_id UInt64,
    customer_id UInt64,
    status String,
    amount_cents UInt64
) ENGINE = MergeTree ORDER BY order_id;
INSERT INTO aevrix_demo_orders VALUES
    (101, 10, 'paid', 12000),
    (102, 20, 'paid', 6500),
    (103, 10, 'pending', 3000),
    (104, 10, 'paid', 4500);
```

For MongoDB, run these statements in a new disposable database in mongosh:

```javascript
db.aevrix_demo_orders.insertMany([
  { order_id: 101, customer_id: 10, status: "paid", amount_cents: 12000 },
  { order_id: 102, customer_id: 20, status: "paid", amount_cents: 6500 },
  { order_id: 103, customer_id: 10, status: "pending", amount_cents: 3000 },
  { order_id: 104, customer_id: 10, status: "paid", amount_cents: 4500 }
])
```

For Redis, connect to a disposable database with redis-cli and set the example counters:

```redis
MSET aevrix:demo:orders:paid 3 aevrix:demo:revenue:cents 23000
```

These fixtures are deliberately small so the answer can be checked by hand. The paid order count is 3, paid revenue is 23,000 cents, and customers 10 and 20 contribute 16,500 and 6,500 cents respectively. Configure read-only credentials for applications after fixture setup; keep secrets out of source. Each network tutorial needs only its own driver/database and fixture. The catalog checks compilation; the isolated live connector suite separately verifies native connectivity and bindings, not the fixture queries on every database.

### SQLite: transactional order processing

Creates a new disposable SQLite database, batches typed inserts in one transaction, proves rollback, then streams a grouped revenue report. Use a fresh file; do not point at an existing database.

**Runnable locally with listed prerequisites.**

File: `examples/database.aev`

```aevrix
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
```

**macOS / Linux**

```sh
aevc check examples/database.aev
aevc build examples/database.aev -o build/sqlite --release
./build/sqlite build/example-orders.sqlite
```

**Windows PowerShell**

```powershell
aevc check examples/database.aev
aevc build examples/database.aev -o build/sqlite.exe --release
.\build\sqlite.exe build/example-orders.sqlite
```

**Expected output** (when prerequisites are met):

```text
Customer: 10 paid cents: 16500
Customer: 20 paid cents: 6500
Paid order count: 3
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


### MySQL: streaming customer sales

Install the matching native client. Configure APP_DB_NAME and AEVRIX_MYSQL_HOST/PORT/USER/PASSWORD for the fixture database. Reuse a native session inside a read-only reporting transaction; scope the cursor before issuing the next query.

**Requires the documented external service; compile-checked, live execution of this tutorial not verified.**

File: `examples/tutorials/mysql.aev`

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
Customer: 10 paid cents: 16500
Customer: 20 paid cents: 6500
Paid order count: 3
```


### MariaDB: grouped revenue and connection reuse

Use a MariaDB native client and the same AEVRIX_MYSQL_* settings. Set APP_DB_NAME to the disposable fixture database. The cursor streams grouped rows without building an Aevrix array of results.

**Requires the documented external service; compile-checked, live execution of this tutorial not verified.**

File: `examples/tutorials/mariadb.aev`

```aevrix
// Read-only sales reporting. Load the documented demo fixtures in a test database first.
let db = sql_open("mariadb", env("APP_DB_NAME"))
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
Customer: 10 paid cents: 16500
Customer: 20 paid cents: 6500
Paid order count: 3
```


### PostgreSQL: native streaming report

Install libpq and set APP_PG_CONN to the authorized libpq DSN for the fixture. The parameter uses $1, while the session retains its connection across statements.

**Requires the documented external service; compile-checked, live execution of this tutorial not verified.**

File: `examples/tutorials/postgresql.aev`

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
Customer: 10 paid cents: 16500
Customer: 20 paid cents: 6500
Paid order count: 3
```


### SQL Server: bound revenue aggregate

Install the optional database bridge and a matching ODBC driver. Set APP_ODBC for the fixture; the aggregate uses one bound status parameter.

**Requires the documented external service; compile-checked, live execution of this tutorial not verified.**

File: `examples/tutorials/sqlserver.aev`

```aevrix
// Read-only report against the documented fixture table.
let total = db_scalar("sqlserver", env("APP_ODBC"), "SELECT COALESCE(SUM(amount_cents), 0) FROM aevrix_demo_orders WHERE status = ?", "paid")
print("Paid revenue cents:", total)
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
Paid revenue cents: 23000
```


### Generic ODBC: read-only aggregate

Install the bridge and appropriate ODBC driver; set APP_ODBC. Use a SQL-compatible fixture database with the documented schema.

**Requires the documented external service; compile-checked, live execution of this tutorial not verified.**

File: `examples/tutorials/odbc.aev`

```aevrix
// Read-only report against the documented fixture table.
let total = db_scalar("odbc", env("APP_ODBC"), "SELECT COALESCE(SUM(amount_cents), 0) FROM aevrix_demo_orders WHERE status = ?", "paid")
print("Paid revenue cents:", total)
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
Paid revenue cents: 23000
```


### Oracle: parameterized revenue calculation

Install the bridge; set APP_ORACLE_DSN and securely provide AEVRIX_ORACLE_USER and AEVRIX_ORACLE_PASSWORD. The Oracle bind placeholder is :1.

**Requires the documented external service; compile-checked, live execution of this tutorial not verified.**

File: `examples/tutorials/oracle.aev`

```aevrix
// Read-only report against the documented fixture table.
let total = db_scalar("oracle", env("APP_ORACLE_DSN"), "SELECT COALESCE(SUM(amount_cents), 0) FROM aevrix_demo_orders WHERE status = :1", "paid")
print("Paid revenue cents:", total)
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
Paid revenue cents: 23000
```


### ClickHouse: columnar revenue aggregation

Install the bridge, create the MergeTree fixture, and set APP_CH_URL to the authorized HTTPS endpoint with database and credentials. ClickHouse receives a typed {p:String} parameter.

**Requires the documented external service; compile-checked, live execution of this tutorial not verified.**

File: `examples/tutorials/clickhouse.aev`

```aevrix
// Read-only report against the documented fixture table.
let total = db_scalar("clickhouse", env("APP_CH_URL"), "SELECT COALESCE(SUM(amount_cents), 0) FROM aevrix_demo_orders WHERE status = {p:String}", "paid")
print("Paid revenue cents:", total)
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
Paid revenue cents: 23000
```


### MongoDB: count matching documents

Install the bridge; set APP_MONGO_URI with the fixture database name. Execute a read-only count command against paid orders.

**Requires the documented external service; compile-checked, live execution of this tutorial not verified.**

File: `examples/tutorials/mongodb.aev`

```aevrix
// Read-only count of paid orders in the documented MongoDB fixture collection.
let result = db_command("mongodb", env("APP_MONGO_URI"), "{\"count\":\"aevrix_demo_orders\",\"query\":{\"status\":\"paid\"}}")
print(result)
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
A JSON response with n equal to 3 and ok equal to 1; other server fields vary.
```


### Redis: fetch application metrics in one command

Install the bridge; set APP_REDIS_URL for the fixture database. MGET reads both counters with one Redis request; no keys are modified.

**Requires the documented external service; compile-checked, live execution of this tutorial not verified.**

File: `examples/tutorials/redis.aev`

```aevrix
// Read-only bulk fetch of two metrics populated by the documented Redis fixture.
let result = db_command("redis", env("APP_REDIS_URL"), "[\"MGET\",\"aevrix:demo:orders:paid\",\"aevrix:demo:revenue:cents\"]")
print(result)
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
["3", "23000"]
```

