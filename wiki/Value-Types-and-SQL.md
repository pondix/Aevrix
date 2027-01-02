# Value classes, generic records, checked results and native SQL

## Generic records

Records are compile-time typed value types. Use one to four explicit type parameters:

```aevrix
struct Pair[A,B] {
    first: A
    second: B
}
let p: Pair[str,u64] = Pair[str,u64]("items", 12)
print(p.first, p.second)
```

Nested records and generic function interoperability work:

```aevrix
struct Box[T] { value: T }
fn box[T](x:T) -> Box[T] => Box[T](x)
let nested = box[Box[str]](box[str]("hello"))
print(nested.value.value)
```

The compiler specializes each concrete combination once, checks the constructor and layout, and emits native C structs. A project may use up to 128 distinct generic specializations; recursive by-value layouts are rejected. Instantiated records follow the same ownership, 32-field, 64-expanded-field and depth-eight constraints as ordinary records.

## Value classes

Classes combine fields and receiver methods. Their constructor takes the fields in declaration order. Methods have an implicit, immutable first receiver `self`, and static dispatch to ordinary typed native functions. There is no runtime method lookup.

```aevrix
class Counter {
    value: u64
    fn add(self, amount) -> Counter => Counter(self.value + amount)
    fn show(self) -> void => print(self.value)
}
count := Counter(1)
count = count.add(2).add(3)
count.show()
```

Output: 6. Fields precede methods; block and expression bodies both work. Constructors, copies, direct mutable field assignments and managed fields use record semantics. A method returns a new value when updating the receiver. This is a value-class model rather than reference identity, inheritance or virtual dispatch. Generic data uses `struct Name[T]`.

```sh
aevc run examples/tutorials/value_classes.aev --release
```

The example prints 12.

## Checked error propagation

Use `let x = try expression` (or `var x = try expression` / `x := try expression`) when the expression returns the same result record type as the enclosing function. A result record has an `ok: bool` and a `value` field. On success the binding receives its value; on failure the function immediately returns the complete record, including any error fields. Compiler-generated cleanup runs in both paths.

```aevrix
struct Result[T] { ok: bool, value: T, error: str }

fn parse(text: str) -> Result[u64] {
    let parsed = try_parse_u64(text)
    if !parsed.ok { return Result[u64](false, 0, "Invalid number") }
    return Result[u64](true, parsed.value, "")
}

fn double(text: str) -> Result[u64] {
    let n = try parse(text)
    return Result[u64](true, n * 2, "")
}
print(double("21").value, double("bad").error)
```

Use a binding statement (not a nested expression) for `try`. This is explicit typed error propagation, not arbitrary exception catching; runtime faults such as invalid indexing still follow the diagnostic path.

## Persistent native SQL

`sql_open` returns a managed native PostgreSQL, MySQL or MariaDB connection; reuse it across statements. `sql_query*` returns a forward-only row cursor, using libpq single-row mode and the MySQL/MariaDB unbuffered result API. It supports text parameters and NULL inspection without loading an entire result into Aevrix memory.

Load the [disposable order fixtures](Database-Examples#database-tutorial-fixture-data) first. This read-only report streams a grouped query and then reuses the same connection for the order count.

```aevrix
// Read-only sales reporting. Load the documented demo fixtures in a test database first.
let db = sql_open("postgres", env("AEVRIX_PG_DSN"))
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

For MySQL or MariaDB, configure `AEVRIX_MYSQL_HOST`, `AEVRIX_MYSQL_PORT`, `AEVRIX_MYSQL_USER`, `AEVRIX_MYSQL_PASSWORD` and supply the database name instead of a PostgreSQL DSN. Use `?` placeholders. The MySQL server prepares the SQL and receives hex-encoded text values in separate session variables, never interpolated into the SQL.

| API | Function |
| --- | --- |
| `sql_open(driver, connection) -> sql_session` | Reusable native connection |
| `sql_begin(db)`, `sql_commit(db)`, `sql_rollback(db)` | Explicit session transaction (void) |
| `sql_exec0`, `sql_exec`, `sql_exec2`, `sql_exec3`, `sql_exec4` | Affected-row count; 0–4 text parameters following session and SQL |
| `sql_query0`, `sql_query`, `sql_query2`, `sql_query3`, `sql_query4` | Streaming cursor; 0–4 text parameters |
| `sql_scalar0`, `sql_scalar`, `sql_scalar2`, `sql_scalar3`, `sql_scalar4` | First column of first row, text; 0–4 text parameters |
| `sql_step(rows) -> bool` | Advance one row |
| `sql_columns(rows) -> u64` | Column count after stepping |
| `sql_is_null(rows, column) -> bool` | NULL check |
| `sql_text(rows, column) -> str` | Copy text result at zero-based index |

For explicit transactions, use sql_begin, sql_commit and sql_rollback as demonstrated above; use rollback instead of commit to discard changes. The example prints the grouped customer totals and paid order count from the fixture. The helpers reject nested transactions, commit or rollback without a matching begin, and transaction changes while a cursor is active. Closing the final session reference disconnects; the server rolls back an unfinished transaction. Do not mix these helpers with raw transaction-control SQL or statements that implicitly commit (for example MySQL DDL): the helper tracks explicit API calls, not arbitrary server-side transaction state. SQL failures remain fatal runtime diagnostics.

A cursor retains its connection. Its scope must end before issuing another command on that connection, as shown above. Early release drains/discards the unfinished result; this and the native client operations can block. Use a single owning application thread, native client connection deadlines and explicit transaction boundaries as appropriate. These APIs are persistent sessions, not an automatic connection pool. SQLite retains its separate typed prepared-statement API; other connectors retain their existing one-shot APIs. Set client library overrides to absolute paths if necessary. PostgreSQL uses `AEVRIX_POSTGRES_LIBRARY`; MySQL/MariaDB use `AEVRIX_MYSQL_LIBRARY`.

The ABI tests exercise parameter binding up to four values, explicit transactions and rollback, connection reuse, cursor lifetime, NULL handling, bounds and early-release draining using deterministic client fixtures. Live connector CI additionally checks four-parameter read-only session queries inside commit and rollback boundaries. Run the integration checks with dedicated test service settings; fixture results alone are not live service certification.

## Native embedder allocator

The runtime C header exports `av_configure_allocator(allocate, deallocate, context)`. Call before `av_init` and before any managed allocation. Provide both callbacks (or neither), with `max_align_t` alignment and an opaque context valid for the runtime lifetime. The runtime zero-initializes custom allocations, enforces its managed-memory budget and releases through the supplied deallocator. Callbacks must not re-enter the Aevrix allocator or throw across the C ABI. This is a native embedding API; ordinary compiled applications use the default allocator.

See `runtime/av_runtime.h` and `tests/test_custom_allocator.py` for a complete embedding test.

---

[Home](Home) · [Examples](Examples-Index) · [Database reference](Database-Reference)
