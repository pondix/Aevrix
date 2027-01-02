# Database tutorial fixtures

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
