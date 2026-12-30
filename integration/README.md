# Live connector qualification

The test runner executes only a parameterized SELECT or PING command against an explicitly supplied test endpoint. It never writes to the remote database, does not print connection strings, and does not automatically connect to any unconfigured server.

Install native client libraries or optional Python packages matching the adapter, then set the relevant environment variables. Use isolated test servers and a least-privilege account. See docs/LANGUAGE-REFERENCE.md for client-specific setup.

| Target | Environment variable |
|---|---|
| PostgreSQL | AEVRIX_IT_POSTGRES_DSN |
| MySQL | AEVRIX_IT_MYSQL_DATABASE plus AEVRIX_IT_MYSQL_HOST/PORT/USER/PASSWORD (or AEVRIX_MYSQL_* fallbacks) |
| MariaDB | AEVRIX_IT_MARIADB_DATABASE plus AEVRIX_IT_MARIADB_HOST/PORT/USER/PASSWORD |
| SQL Server | AEVRIX_IT_SQLSERVER_ODBC |
| Generic ODBC | AEVRIX_IT_GENERIC_ODBC |
| Oracle | AEVRIX_IT_ORACLE_DSN plus AEVRIX_ORACLE_USER/PASSWORD |
| ClickHouse | AEVRIX_IT_CLICKHOUSE_URL |
| MongoDB | AEVRIX_IT_MONGO_URI |
| Redis | AEVRIX_IT_REDIS_URL |

```sh
python3 integration/run.py
python3 integration/run.py --require postgres mysql mariadb
python3 integration/run.py --require-all
```

By default, unconfigured connections are reported as NOT RUN. The strict gate fails if a required adapter isn't executed successfully. Evidence is written to build/database-evidence.json. The connection string, secrets, and raw query results are not stored in evidence.
