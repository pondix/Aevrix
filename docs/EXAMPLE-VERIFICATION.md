# Tutorial verification

Local Linux x86_64 check for the database tutorial refresh: 35 examples compiled, 23 local execution outputs passed, 12 external-service tutorials compiled. The new SQLite transactional sales workload was executed against a fresh database and its grouped customer totals, rollback and paid-order count passed. The external fixture tutorials were not executed against live servers in this run. Prior live connector CI tests connection and parameter round trips; those are not live certifications of the new tutorial queries.

Source digest: `20c7778e831efeda5d39ea9e7d28b7e34d61624232da1ee15ea02d18d8078613`.

```text
hello: compiled and output verified
functions: compiled and output verified
modern: compiled and output verified
interactive: compiled and output verified
records: compiled and output verified
generics: compiled and output verified
results: compiled and output verified
tasks: compiled and output verified
add: compiled and output verified
project: compiled and output verified
arrays: compiled and output verified
dictionaries: compiled and output verified
numbers: compiled and output verified
json: compiled and output verified
files: compiled and output verified
pipeline: compiled and output verified
composed: compiled and output verified
aggregate: compiled and output verified
sqlite: compiled and output verified
transactions: compiled and output verified
prepared: compiled and output verified
mysql: compiled; external service not run
mariadb: compiled; external service not run
postgresql: compiled; external service not run
sqlserver: compiled; external service not run
odbc: compiled; external service not run
oracle: compiled; external service not run
clickhouse: compiled; external service not run
mongodb: compiled; external service not run
redis: compiled; external service not run
http: compiled and output verified
web: compiled and output verified
chat: compiled; external service not run
compatible: compiled; external service not run
embeddings: compiled; external service not run
35 compiled; 23 local execution outputs passed; 12 external-service tutorials compile-only.
```
