# Standard library API reference

The native API catalog contains 228 documented signatures across 215 distinct names, including overloads and convenience aliases. Run `aevc stdlib` to print the exact signatures supported by your installed compiler. This page organizes the reference by purpose and then lists the complete signature catalog.

| Area | Reference |
| --- | --- |
| Text, conversions, arrays, files and JSON | Descriptions below |
| Database sessions and prepared statements | [Database reference](Database-Reference) |
| AI chat, embeddings and HTTP | [AI applications](AI-Applications) |
| Tasks and dictionaries | [Advanced language](Advanced-Language) |

## Standard library


| Function                                                      | Signature / purpose                                                                                        |
|---------------------------------------------------------------|------------------------------------------------------------------------------------------------------------|
| print                                                         | `print(values...) -> void` — print zero or more scalar values separated by spaces, then newline.                                           |
| print_u64, print_i64, print_f64                               | Typed print variants.                                                                                      |
| write                                                         | `write(str) -> void` — output without newline.                                                             |
| argc / arg                                                    | `argc() -> u64`; `arg(u64) -> str` — argument count and indexed CLI argument, including program name at 0. |
| env                                                           | `env(str) -> str` — environment variable, empty if absent.                                                 |
| concat / length                                               | `concat(str,str) -> str`; `length(str) -> u64` in bytes.                                                   |
| to_str / parse_u64                                            | `to_str(u64) -> str`; `parse_u64(str) -> u64` — decimal, checked parsing.                                  |
| to_i64 / to_u64                                               | Checked conversions between unsigned and signed integer types.                                             |
| read_file / write_file                                        | `read_file(str) -> str`; `write_file(str,str) -> void` — read/write a complete text file.                  |
| read_stdin                                                    | `read_stdin(u64) -> str` — read input until EOF, capped by requested maximum (up to 16 MiB).               |
| array_u64 / array_f64                                         | `array_u64(u64) -> u64s`; `array_f64(u64) -> f64s`.                                                        |
| get_u64 / get_f64                                             | Accept typed array and u64 index; return scalar.                                                           |
| set_u64 / set_f64                                             | Accept typed array, index and matching value; return void.                                                 |
| size_u64 / size_f64                                           | Return u64 array length.                                                                                   |
| memory_live / memory_peak                                     | `() -> u64` — currently live managed bytes (including metadata) and peak managed bytes.                    |
| sqlite_open                                                   | `sqlite_open(str) -> sqlite` — persistent session.                                                         |
| sqlite_exec / sqlite_scalar                                   | Accept sqlite handle, SQL template and one bound text parameter; return u64 or str respectively.           |
| sqlite_exec0 / sqlite_scalar0                                 | Same session APIs without a parameter.                                                                     |
| sqlite_begin / sqlite_commit / sqlite_rollback                | Transaction control, accepting a sqlite handle and returning void.                                         |
| sqlite_prepare / sqlite_bind\_\* / sqlite_step / sqlite_reset | Reusable parameterized statements and typed results; see the complete prepared statement API.              |
| db_exec / db_scalar                                           | SQL operations with one bound text parameter; see database reference.                                      |
| db_exec0 / db_scalar0                                         | SQL operations without parameters.                                                                         |
| db_command                                                    | MongoDB/Redis JSON command adapter.                                                                        |


File errors, parse errors and unavailable database operations terminate with a runtime diagnostic. No exception handling, asynchronous I/O or streaming file APIs are implemented yet.

## Extended standard library

The standard library includes a broad set of native APIs. The complete signature list is also available offline from the native compiler with `aevc stdlib`.

### Strings and text

Strings are NUL-free byte strings. Positions and lengths are bytes; case conversion and whitespace trimming are ASCII-only. Slice and repeat bounds are checked. Search returns UINT64_MAX when absent. Replacement is nonoverlapping and rejects an empty pattern. Single-byte repetition and one-byte-to-one-byte replacement use specialized linear writes into a managed destination.


| Signature                           | Purpose                                 |
|-------------------------------------|-----------------------------------------|
| `str_contains(str, str) -> bool`    | Substring membership                    |
| `str_starts(str, str) -> bool`      | Prefix membership                       |
| `str_ends(str, str) -> bool`        | Suffix membership                       |
| `str_find(str, str) -> u64`         | First byte offset or UINT64_MAX         |
| `str_slice(str, u64, u64) -> str`   | Copy byte range (start, length)         |
| `str_lower(str) -> str`             | ASCII lower-case copy                   |
| `str_upper(str) -> str`             | ASCII upper-case copy                   |
| `str_trim(str) -> str`              | Trim ASCII whitespace                   |
| `str_repeat(str, u64) -> str`       | Repeat text count times                 |
| `str_replace(str, str, str) -> str` | Replace every nonoverlapping occurrence |


### Conversions and mathematics

Integer conversions reject overflow. Float-to-integer truncates toward zero after range checks; integer-to-f64 may lose precision. Parsing rejects nonfinite or out-of-range values. Math functions follow IEEE/libm behavior, including nonfinite results for invalid domains. Bit leading/trailing zero count returns 64 on zero.


| Signature                     | Purpose                         |
|-------------------------------|---------------------------------|
| `parse_i64(str) -> i64`       | Parse signed decimal integer    |
| `i64_str(i64) -> str`         | Signed integer to decimal text  |
| `parse_f64(str) -> f64`       | Parse finite decimal float      |
| `f64_str(f64) -> str`         | Finite float to round-trip text |
| `finite(f64) -> bool`         | Check whether f64 is finite     |
| `u64_f64(u64) -> f64`         | Unsigned integer to float       |
| `i64_f64(i64) -> f64`         | Signed integer to float         |
| `f64_u64(f64) -> u64`         | Checked truncate to unsigned    |
| `f64_i64(f64) -> i64`         | Checked truncate to signed      |
| `math_sqrt(f64) -> f64`       | Mathematical sqrt function      |
| `math_log(f64) -> f64`        | Mathematical log function       |
| `math_exp(f64) -> f64`        | Mathematical exp function       |
| `math_sin(f64) -> f64`        | Mathematical sin function       |
| `math_cos(f64) -> f64`        | Mathematical cos function       |
| `math_tan(f64) -> f64`        | Mathematical tan function       |
| `math_floor(f64) -> f64`      | Mathematical floor function     |
| `math_ceil(f64) -> f64`       | Mathematical ceil function      |
| `math_round(f64) -> f64`      | Mathematical round function     |
| `math_abs(f64) -> f64`        | Mathematical abs function       |
| `math_pow(f64, f64) -> f64`   | Mathematical pow function       |
| `math_atan2(f64, f64) -> f64` | Mathematical atan2 function     |
| `math_pi() -> f64`            | Mathematical pi function        |
| `bit_count(u64) -> u64`       | Population count                |
| `bit_clz(u64) -> u64`         | Leading zero count              |
| `bit_ctz(u64) -> u64`         | Trailing zero count             |


### Arrays and numerical algorithms

A half-open range such as `for i in 0..len(values)` (or `range(len(values))`) over an immutable array descriptor proves that the direct `values[i]` index is valid. Both reads and writes can lower to direct access inside that specific loop; the same array's elements remain mutable. Mutable descriptors, different arrays, computed indices such as `i+1`, and arbitrary indices retain their normal runtime checks.

Fill and sort mutate the referenced array; clone and slice allocate independent managed buffers. Search expects sorted ascending u64s and returns the first matching index or UINT64_MAX. Lower and upper bounds return insertion positions in the range [0, length]: the first index with value >= or > the search key, respectively. Unsigned sorting uses allocation-free MSD radix partitioning for arrays of at least 1,024 elements and typed introsort for smaller spans; f64 uses typed introsort. For a large span whose keys differ in only one byte, the unsigned sorter reconstructs values from the histogram, preserving the remaining bytes exactly. Introsort has bounded recursion and heapsort fallback. Sum u64 wraps, strict f64 accumulation is sequential, and dot checks equal lengths. f64 sort requires all elements finite.


| Signature                           | Purpose                           |
|-------------------------------------|-----------------------------------|
| `fill_u64(u64s, u64) -> void`       | Fill all elements in place        |
| `slice_u64(u64s, u64, u64) -> u64s` | Copy bounded range                |
| `clone_u64(u64s) -> u64s`           | Independent array copy            |
| `sort_u64(u64s) -> void`            | Sort ascending in place           |
| `sum_u64(u64s) -> u64`              | Sum elements                      |
| `fill_f64(f64s, f64) -> void`       | Fill all elements in place        |
| `slice_f64(f64s, u64, u64) -> f64s` | Copy bounded range                |
| `clone_f64(f64s) -> f64s`           | Independent array copy            |
| `sort_f64(f64s) -> void`            | Sort ascending in place           |
| `sum_f64(f64s) -> f64`              | Sum elements                      |
| `search_u64(u64s, u64) -> u64`      | First match, or UINT64_MAX         |
| `lower_bound_u64(u64s, u64) -> u64` | First index with value >= key    |
| `upper_bound_u64(u64s, u64) -> u64` | First index with value > key      |
| `dot_f64(f64s, f64s) -> f64`        | Dot product of equal-sized arrays |


### Filesystem and system

File operations use host permissions. file_exists/dir_exists distinguish regular files/directories. dir_create is nonrecursive; returns false for an existing directory. file_remove deletes a file, or returns false when missing; it does not recursively delete directories. path_join expects relative second paths, does not confine to a sandbox. Clocks report wall time in milliseconds or monotonic nanoseconds, not CPU time. Sleep is bounded to one day.


| Signature                       | Purpose                          |
|---------------------------------|----------------------------------|
| `file_exists(str) -> bool`      | Regular file exists              |
| `dir_exists(str) -> bool`       | Directory exists                 |
| `dir_create(str) -> bool`       | Create one directory             |
| `file_remove(str) -> bool`      | Unlink one file                  |
| `file_size(str) -> u64`         | Regular file size in bytes       |
| `file_append(str, str) -> void` | Append text                      |
| `path_join(str, str) -> str`    | Join path and relative component |
| `cwd() -> str`                  | Current working directory        |
| `os_name() -> str`              | Target OS identifier             |
| `arch_name() -> str`            | Target architecture identifier   |
| `unix_ms() -> u64`              | Epoch milliseconds               |
| `monotonic_ns() -> u64`         | Monotonic nanoseconds            |
| `cpu_count() -> u64`            | Logical CPU count                |
| `sleep_ms(u64) -> void`         | Sleep milliseconds               |


### JSON

JSON inputs limited to 16 MiB and nesting 64. UTF-8 and Unicode escapes checked. json_get/json_index return raw JSON fragments; use json_string to decode strings. json_has is object membership, json_length is array length. Object lookup uses first matching key. JSON strings containing NUL cannot be decoded into str. Numeric embeddings return f64s.


| Signature                     | Purpose                                    |
|-------------------------------|--------------------------------------------|
| `json_valid(str) -> bool`     | Validate a complete JSON document          |
| `json_quote(str) -> str`      | Escape text as JSON string                 |
| `json_string(str) -> str`     | Decode a JSON string                       |
| `json_kind(str) -> str`       | Type: object/array/string/number/null/bool |
| `json_has(str, str) -> bool`  | Object key exists                          |
| `json_get(str, str) -> str`   | Extract raw member by key                  |
| `json_index(str, u64) -> str` | Extract raw element by zero-based index    |
| `json_length(str) -> u64`     | Count array elements                       |
| `json_f64_array(str) -> f64s` | Parse numeric JSON array into f64s         |


### HTTP and native LLM APIs

Dynamically loads native libcurl. HTTP/HTTPS only, no redirects, TLS verification enabled. Empty token for unauthenticated local HTTP; bearer credentials require HTTPS. Non-2xx, timeout or invalid format fails with a diagnostic. JSON/response cap 16 MiB, timeout 1–300000 ms. Chat and embeddings call separate model services, not an embedded inference engine.


| Signature                                    | Purpose                                                       |
|----------------------------------------------|---------------------------------------------------------------|
| `http_get(str, str, u64) -> str`             | GET(url, token, timeout)                                      |
| `http_post_json(str, str, str, u64) -> str`  | POST(url, token, JSON body, timeout)                          |
| `llm_chat(str, str, str, str, u64) -> str`   | Compatible chat(endpoint, token, model, prompt, timeout)      |
| `ollama_chat(str, str, str, u64) -> str`     | Ollama chat(endpoint, model, prompt, timeout)                 |
| `llm_embed(str, str, str, str, u64) -> f64s` | Compatible embeddings(endpoint, token, model, input, timeout) |
| `ollama_embed(str, str, str, u64) -> f64s`   | Ollama embeddings(endpoint, model, input, timeout)            |


### Worked example

    fn main() -> void {
        print(str_upper(str_trim("  Aevrix  ")));
        let data = array_u64(4);
        data[0] = 9;
        data[1] = 2;
        data[2] = 7;
        data[3] = 4;
        sort_u64(data);
        print(sum_u64(data));
        print(math_sqrt(81.0));
        let input = "{\"language\":\"Aevrix\",\"values\":[1,2.5,4]}";
        print(json_string(json_get(input, "language")));
        let v = json_f64_array(json_get(input, "values"));
        print(dot_f64(v, v));
        print(os_name());
        print(arch_name());
    }

    aevc build examples/stdlib.aev --release
    ./stdlib

## Complete signature catalog

[A](#a) · [B](#b) · [C](#c) · [D](#d) · [E](#e) · [F](#f) · [G](#g) · [H](#h) · [I](#i) · [J](#j) · [L](#l) · [M](#m) · [O](#o) · [P](#p) · [R](#r) · [S](#s) · [T](#t) · [U](#u) · [W](#w)

### A

```text
arch_name() -> str
arg(u64) -> str
argc() -> u64
array_f64(u64) -> f64s
array_u64(u64) -> u64s
assert(bool) -> void
assert(bool, str) -> void
await(task_T) -> T
await_bool(task_bool) -> bool
await_f64(task_f64) -> f64
await_i64(task_i64) -> i64
await_u64(task_u64) -> u64
```

### B

```text
bit_clz(u64) -> u64
bit_count(u64) -> u64
bit_ctz(u64) -> u64
```

### C

```text
clone(f64s) -> f64s
clone(u64s) -> u64s
clone_f64(f64s) -> f64s
clone_u64(u64s) -> u64s
concat(str, str) -> str
cpu_count() -> u64
cwd() -> str
```

### D

```text
db_command(str, str, str) -> str
db_exec(str, str, str, str) -> u64
db_exec0(str, str, str) -> u64
db_scalar(str, str, str, str) -> str
db_scalar0(str, str, str) -> str
dict_bool() -> dict_bool
dict_f64() -> dict_f64
dict_get_bool(dict_bool, str) -> bool
dict_get_f64(dict_f64, str) -> f64
dict_get_i64(dict_i64, str) -> i64
dict_get_or_bool(dict_bool, str, bool) -> bool
dict_get_or_f64(dict_f64, str, f64) -> f64
dict_get_or_i64(dict_i64, str, i64) -> i64
dict_get_or_str(dict_str, str, str) -> str
dict_get_or_u64(dict_u64, str, u64) -> u64
dict_get_str(dict_str, str) -> str
dict_get_u64(dict_u64, str) -> u64
dict_has_bool(dict_bool, str) -> bool
dict_has_f64(dict_f64, str) -> bool
dict_has_i64(dict_i64, str) -> bool
dict_has_str(dict_str, str) -> bool
dict_has_u64(dict_u64, str) -> bool
dict_i64() -> dict_i64
dict_len_bool(dict_bool) -> u64
dict_len_f64(dict_f64) -> u64
dict_len_i64(dict_i64) -> u64
dict_len_str(dict_str) -> u64
dict_len_u64(dict_u64) -> u64
dict_put_bool(dict_bool, str, bool) -> void
dict_put_f64(dict_f64, str, f64) -> void
dict_put_i64(dict_i64, str, i64) -> void
dict_put_str(dict_str, str, str) -> void
dict_put_u64(dict_u64, str, u64) -> void
dict_remove_bool(dict_bool, str) -> bool
dict_remove_f64(dict_f64, str) -> bool
dict_remove_i64(dict_i64, str) -> bool
dict_remove_str(dict_str, str) -> bool
dict_remove_u64(dict_u64, str) -> bool
dict_str() -> dict_str
dict_u64() -> dict_u64
dir_create(str) -> bool
dir_exists(str) -> bool
dot_f64(f64s, f64s) -> f64
```

### E

```text
env(str) -> str
```

### F

```text
f64_i64(f64) -> i64
f64_str(f64) -> str
f64_u64(f64) -> u64
file_append(str, str) -> void
file_exists(str) -> bool
file_remove(str) -> bool
file_size(str) -> u64
fill_f64(f64s, f64) -> void
fill_u64(u64s, u64) -> void
finite(f64) -> bool
```

### G

```text
get(dict_T, str) -> T
get(dict_T, str, T) -> T
get_f64(f64s, u64) -> f64
get_u64(u64s, u64) -> u64
```

### H

```text
has(dict_T, str) -> bool
http_get(str, str, u64) -> str
http_post_json(str, str, str, u64) -> str
```

### I

```text
i64_f64(i64) -> f64
i64_str(i64) -> str
input() -> str
input(str) -> str
```

### J

```text
json_f64_array(str) -> f64s
json_get(str, str) -> str
json_has(str, str) -> bool
json_index(str, u64) -> str
json_kind(str) -> str
json_length(str) -> u64
json_quote(str) -> str
json_string(str) -> str
json_valid(str) -> bool
```

### L

```text
len(dict_T) -> u64
len(f64s) -> u64
len(str) -> u64
len(u64s) -> u64
length(str) -> u64
llm_chat(str, str, str, str, u64) -> str
llm_embed(str, str, str, str, u64) -> f64s
lower_bound_u64(u64s, u64) -> u64
```

### M

```text
math_abs(f64) -> f64
math_atan2(f64, f64) -> f64
math_ceil(f64) -> f64
math_cos(f64) -> f64
math_exp(f64) -> f64
math_floor(f64) -> f64
math_log(f64) -> f64
math_pi() -> f64
math_pow(f64, f64) -> f64
math_round(f64) -> f64
math_sin(f64) -> f64
math_sqrt(f64) -> f64
math_tan(f64) -> f64
memory_live() -> u64
memory_peak() -> u64
monotonic_ns() -> u64
```

### O

```text
ollama_chat(str, str, str, u64) -> str
ollama_embed(str, str, str, u64) -> f64s
os_name() -> str
```

### P

```text
parse_f64(str) -> f64
parse_i64(str) -> i64
parse_u64(str) -> u64
path_join(str, str) -> str
print() -> void
print(str) -> void
print(str|u64|i64|f64|bool, ...) -> void
print_f64(f64) -> void
print_i64(i64) -> void
print_u64(u64) -> void
put(dict_T, str, T) -> void
```

### R

```text
read_file(str) -> str
read_stdin(u64) -> str
remove(dict_T, str) -> bool
```

### S

```text
search_u64(u64s, u64) -> u64
set_f64(f64s, u64, f64) -> void
set_u64(u64s, u64, u64) -> void
size_f64(f64s) -> u64
size_u64(u64s) -> u64
sleep_ms(u64) -> void
slice(f64s, u64, u64) -> f64s
slice(str, u64, u64) -> str
slice(u64s, u64, u64) -> u64s
slice_f64(f64s, u64, u64) -> f64s
slice_u64(u64s, u64, u64) -> u64s
sort(f64s) -> void
sort(u64s) -> void
sort_f64(f64s) -> void
sort_u64(u64s) -> void
spawn(task_function, args...) -> task_T
sql_begin(sql_session) -> void
sql_columns(sql_rows) -> u64
sql_commit(sql_session) -> void
sql_exec(sql_session, str, str) -> u64
sql_exec0(sql_session, str) -> u64
sql_exec2(sql_session, str, str, str) -> u64
sql_exec3(sql_session, str, str, str, str) -> u64
sql_exec4(sql_session, str, str, str, str, str) -> u64
sql_is_null(sql_rows, u64) -> bool
sql_open(str, str) -> sql_session
sql_query(sql_session, str, str) -> sql_rows
sql_query0(sql_session, str) -> sql_rows
sql_query2(sql_session, str, str, str) -> sql_rows
sql_query3(sql_session, str, str, str, str) -> sql_rows
sql_query4(sql_session, str, str, str, str, str) -> sql_rows
sql_rollback(sql_session) -> void
sql_scalar(sql_session, str, str) -> str
sql_scalar0(sql_session, str) -> str
sql_scalar2(sql_session, str, str, str) -> str
sql_scalar3(sql_session, str, str, str, str) -> str
sql_scalar4(sql_session, str, str, str, str, str) -> str
sql_step(sql_rows) -> bool
sql_text(sql_rows, u64) -> str
sqlite_begin(sqlite) -> void
sqlite_bind_f64(stmt, u64, f64) -> void
sqlite_bind_i64(stmt, u64, i64) -> void
sqlite_bind_null(stmt, u64) -> void
sqlite_bind_str(stmt, u64, str) -> void
sqlite_bind_u64(stmt, u64, u64) -> void
sqlite_column_count(stmt) -> u64
sqlite_column_f64(stmt, u64) -> f64
sqlite_column_i64(stmt, u64) -> i64
sqlite_column_is_null(stmt, u64) -> bool
sqlite_column_str(stmt, u64) -> str
sqlite_column_u64(stmt, u64) -> u64
sqlite_commit(sqlite) -> void
sqlite_exec(sqlite, str, str) -> u64
sqlite_exec0(sqlite, str) -> u64
sqlite_execute(stmt) -> u64
sqlite_open(str) -> sqlite
sqlite_prepare(sqlite, str) -> stmt
sqlite_reset(stmt) -> void
sqlite_rollback(sqlite) -> void
sqlite_scalar(sqlite, str, str) -> str
sqlite_scalar0(sqlite, str) -> str
sqlite_step(stmt) -> bool
str_contains(str, str) -> bool
str_ends(str, str) -> bool
str_find(str, str) -> u64
str_lower(str) -> str
str_repeat(str, u64) -> str
str_replace(str, str, str) -> str
str_slice(str, u64, u64) -> str
str_starts(str, str) -> bool
str_trim(str) -> str
str_upper(str) -> str
sum(f64s) -> f64
sum(u64s) -> u64
sum_f64(f64s) -> f64
sum_u64(u64s) -> u64
```

### T

```text
to_i64(u64) -> i64
to_str(u64) -> str
to_u64(i64) -> u64
try_await(task_T) -> TaskResultT
try_await_bool(task_bool) -> TaskResultBOOL
try_await_f64(task_f64) -> TaskResultF64
try_await_i64(task_i64) -> TaskResultI64
try_await_u64(task_u64) -> TaskResultU64
try_parse_i64(str) -> ParseI64
try_parse_u64(str) -> ParseU64
```

### U

```text
u64_f64(u64) -> f64
unix_ms() -> u64
upper_bound_u64(u64s, u64) -> u64
```

### W

```text
write(str) -> void
write_file(str, str) -> void
```

---

[Home](Home) · [Examples](Examples-Index) · [Language reference](Language-Reference) · [Data examples](Data-Examples) · [Canonical repository reference](https://github.com/pondix/Aevrix/blob/main/docs/LANGUAGE-REFERENCE.md)
