# Aevrix language and runtime reference

Technical language reference. Historical benchmark figures retain their original scope; see the current qualification receipt for this source.

## Compiler commands

The `aevc` command is the single entry point. The Windows wrapper `aevc.cmd` takes the same arguments. After the one-time bootstrap use the native binary on PATH; no Python command is required. The source-folder shell/batch wrappers bootstrap the native compiler when missing.

<div class="table-scroll">

| Command                        | Purpose                                                                                                                                    |
|--------------------------------|--------------------------------------------------------------------------------------------------------------------------------------------|
| `aevc --version`               | Print compiler version.                                                                                                                    |
| `aevc check SOURCE`            | Lex, parse and type-check source. Does not execute it.                                                                                     |
| `aevc emit SOURCE [-o FILE.c]` | Generate C11 source. Kernel modules additionally generate a .h header. The output path is optional; when omitted, it uses the source stem. |
| `aevc run SOURCE [--release] [-- ARGS...]` | Compile and execute a general program natively in a temporary directory, then return its exit status. |
| `aevc pkg init NAME`, `pkg add NAME FILE.aev`, `pkg list`, `pkg check/build/run`, `pkg remove NAME` | Native offline project and vendored local dependency management; see advanced language guide. |
| `aevc build SOURCE -o OUTPUT`  | Compile a function program into an executable, or a kernel-only source into a shared library and C ABI header.                             |

</div>

<div class="table-scroll">

| Option               | Meaning                                                                                                                                                                                           |
|----------------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `--kernels FILE.aev` | Attach a kernel module to a general program. Repeat for multiple modules.                                                                                                                         |
| `--threads N`        | Maximum 1–32 workers for sufficiently large maps, unsigned reductions and relaxed f64 reductions. Higher caps adapt active worker count to input length. Default: 1. Smaller kernels and strict f64 reductions remain sequential. |
| `--release`          | Host CPU optimization and up to four workers unless overridden. Does not relax math or bounds checks.                                                                                             |
| `--native`           | Tune for build-host CPU; resulting program may require the same instruction set.                                                                                                                  |
| `--fast-math`        | Opt in to potentially non-IEEE-preserving floating-point transformations, including multicore f64 reductions if threads are enabled. C runtime finite-value safety checks remain enabled.                                                     |
| `--llvm-unroll auto/1/2/4/8` | Select independent scalar accumulators for eligible integer reductions under the LLVM backend. Auto tunes ARM64; 1 disables manual unrolling. Cannot combine manual unrolling with explicit packed vector widths above 1. |
| `--opt-level 0..3` | Select C/LLVM optimization; default 3. Level 0 is useful for quick development builds. Explicit levels cannot be combined with sanitizer builds (which use level 1). |
| `--build-jobs 1..16` | Parallel compilation of independent C translation units in general programs, including hybrid builds. Default 1; kernel-only single-unit builds are unchanged. Independent of `--threads`. |
| `--profile-build` | Print frontend, backend and total compilation wall-clock milliseconds to stderr; program stdout is unchanged. |
| `--lto`              | Enable link-time optimization, if supported by compiler and linker.                                                                                                                               |
| `--sanitize`         | Address/undefined-behavior diagnostic build, where supported. Not for benchmark results.                                                                                                          |
| `--ubsan`            | Undefined-behavior checks without AddressSanitizer.                                                                                                                                               |
| `--cc COMMAND`       | Select compatible C compiler; otherwise use CC or host default.                                                                                                                                   |
| `--target OS`        | Choose intended OS ABI. Values: host, linux, windows, macos, freebsd, openbsd, netbsd, dragonfly, illumos, android.                                                                               |

</div>

    ./aevc run examples/tutorials/modern.aev --release
    ./aevc check examples/hello.aev
    ./aevc build examples/hello.aev -o build/hello --release --lto
    ./aevc emit examples/analytics.aev -o build/analytics.c --threads 4
    ./aevc build examples/hybrid.aev -o build/hybrid --kernels examples/analytics.aev --release
    ./build/hybrid

For .so/.dll/.dylib output, use a kernel source as the input and the extension for your target. Portable C output for a general program requires `runtime/av_runtime.c`, `runtime/av_db.c` and include path `runtime/` when building manually.

## Syntax reference

See [advanced language](ADVANCED-LANGUAGE.md) for complete advanced syntax, type rules, examples, async compute tasks and local packages. Use the native compiler for all current language features; the Python reference covers an earlier subset.

A source file contains general functions (`fn`), records (`struct`), scalar compute functions (`task`) and/or top-level executable statements, or data-parallel kernels (`kernel`). These are separate module kinds in this release candidate. Identifiers are case-sensitive; use ASCII letters, digits and underscores, beginning with a letter or underscore. Comments begin with `//` or `#` and continue to the end of the line.

### Quick syntax: one-line programs and everyday code

```aevrix
print("Hello, Aevrix!")
```

```aevrix
let name = "Nick"
print("Hello, " + name)
let prices = [10, 20, 30]
var total = 0
for price in prices {
    total = total + price
}
if total > 50 {
    print(total)
}
```

General programs can place executable statements after their optional function declarations. The compiler lowers them to an implicit void entry point; no interpreter or extra runtime is introduced. Imported modules contain declarations only. Use either an explicit main function or top-level statements, not both. A non-void main is still required for custom process exit codes.

Newlines or closing braces end complete statements; semicolons are optional, but separate multiple statements on one line with semicolons. Expressions may span multiple lines when incomplete (after an operator, inside a call, or inside a literal); return values must begin on the same line as return. Parentheses are optional around if/while conditions and for clauses. Use braces for blocks and else if for multiple conditions. Numeric array literals infer a single element type (u64 or f64); mixed and empty literals are rejected. Use array_u64(0) or array_f64(0) for empty arrays. Strings support + for concatenation. Existing explicit syntax and kernel syntax remain valid.

### Compact functions, declarations and ranges

```aevrix
fn square(x) => x * x
fn label(name: str) -> str => "Hello, " + name

total := 0
for i in 1..6 {
    total += square(i)
}
print(label("Aevrix"), total)
```

- Omitted general-function parameter types are `u64`. A `=>` body defaults to a `u64` result; declare a different result with `-> TYPE`. A block function without a result type still returns void.
- `name := expression` declares a mutable local using the expression's static type. `let` remains immutable and `var` remains available; assigning to an undeclared name is still an error.
- `for i in start..end` uses exclusive end bounds. Add `by step` for a positive u64 step, for example `0..10 by 2`. Both bounds and the step are evaluated once.
- Expression bodies begin on the same line as the arrow; wrap a multiline expression in parentheses. A newline or semicolon ends the body. Tasks support the same general shorthand. Kernels can use `kernel total(a:u64[]) -> u64 => sum(a)`, preserving explicit ABI types.
- See [simple syntax](SIMPLE-SYNTAX.md) for additional examples and exact behavior. The explicit forms compile with the same checks.

### Everyday shorthand

```aevrix
let prices = [10, 20, 30]
prices[1] += 5
print("Items:", len(prices), "Total:", sum(prices))

var balance = -10i64
balance += 3i64
assert(balance == -7i64, "unexpected balance")

for i in range(0, 7, 2) {
    print(i)
}
```

Compound assignments `+= -= *= /= %=` work on mutable numeric variables and numeric array elements, subject to existing arithmetic type and bounds checks. Strings support `+=` for concatenation. Array indices and the previous element value are evaluated once, before the right-hand side. Reassignment of immutable scalar bindings is rejected. Signed arithmetic is checked; unsigned addition, subtraction and multiplication wrap. Floating-point remainder is not supported.

| Convenience call | Behavior |
|---|---|
| `len(value)` | Byte length of str or element count of u64s/f64s. |
| `sum(array)` | Numeric total, same semantics as typed sum. |
| `sort(array)` | Sort numeric array in place. |
| `clone(array)` | Independent numeric array copy. |
| `slice(array, start, count)` | Copy checked numeric subrange by start and count. |
| `print(a, b, ...)` | Print scalars left-to-right, space-separated and followed by a newline; print() emits a newline. |
| `input()`, `input(prompt)` | Read one line from stdin, optional flushed string prompt. EOF returns an empty string. LF and CRLF terminators are stripped; lines above 65,536 bytes or containing NUL are rejected. |
| `assert(condition)`, `assert(condition, message)` | Exit with a diagnostic if bool condition is false, including release builds. |

Convenience calls resolve to statically typed operations. Existing explicit builtins remain available, and user-defined function names take precedence. No dynamic type dispatch is introduced.

To compile and run interactively:

```sh
aevc run examples/tutorials/interactive.aev --release
aevc run examples/tutorials/arguments.aev -- 19 23
```

The native run command targets the current host, accepts build flags such as --release and --kernels, passes arguments after --, and normally removes its temporary executable after execution. It does not create an output binary in the project. Use build for deployment artifacts. Function declarations precede top-level executable statements.

### Functions, types and entry point

    fn factorial(n: u64) -> u64 {
        if (n < 2) { return 1; }
        else { return n * factorial(n - 1); }
    }
    fn main() -> void {
        print(factorial(10));
    }

Functions may call earlier or later functions and themselves. Executables can use top-level statements or an explicit `fn main()` (equivalent to `fn main() -> void`) or `fn main() -> u64` without parameters; void exits with zero, a u64 result is an exit status capped at 255. Omit the result annotation only for a void function. Non-void functions must return a value of the declared type on all statically recognized paths. No implicit type coercion exists.

### Variables, assignment and scope

    let label = "Aevrix";
    let width: u64 = 10;
    var count: u64 = 0;
    while (count < width) {
        print(count);
        count = count + 1;
    }

`let` bindings are immutable, `var` bindings may be reassigned with the same type. Local types are inferred if omitted. The compiler rejects duplicate visible variable names, use before declaration, invalid assignments and unused non-void expressions. Arrays are reference-like handles; immutable bindings do not prohibit mutation of their elements using the array API.

### Conditional execution and loops

    fn classify(n: u64) -> str {
        if (n == 0) {
            return "zero";
        } else {
            return "positive";
        }
    }

Conditions are bool. Blocks require braces. Use `else if` for additional branches, or nested `if` inside `else`. While loops re-evaluate their conditions. The current syntax supports exclusive u64 ranges, break and continue. Switch, match, general exceptions and classes are not implemented. Records, generics, dictionaries and compute tasks are described in the advanced language guide. For local imports see multi-file projects.

### Range loops, direct indexing and scope cleanup

    fn main() -> void {
        let a = array_u64(8);
        for (i in range(0, size_u64(a))) {
            a[i] = i * i;
            if (i == 3) { continue; }
            if (i == 6) { break; }
            print(a[i]);
        }
    }

A range evaluates its start, end and optional step once, is end-exclusive, and does not iterate if start is at least end. `range(end)` starts at zero. `range(start, end, step)` uses a positive u64 step, rejects zero and safely stops before unsigned overflow. Use `for value in array { ... }` to iterate directly over numeric array elements, with an immutable scalar loop variable. The loop variable is immutable. A managed local releases its reference on scope exit, return, break or continue. Array index expressions are u64 and checked. Use `a[i]` for reads and `a[i] = value;` for writes to an array binding; equivalent get/set library calls remain supported.

### Evaluation and expressions

General function arguments and expressions evaluate left-to-right. Logical operators short-circuit. Parentheses override precedence. Function calls use comma-separated arguments, and complete statements end with newlines, closing braces, or semicolons. String literals use JSON-style escape sequences; embedded NUL is rejected. Unsuffixed integer literals are u64; the optional u64 suffix is explicit. Use i64 suffixes (for example -42i64) for checked signed integers in general programs. Decimal or exponent literals are f64. Unsuffixed negative integer expressions retain modulo-2⁶⁴ behavior. Mixed numeric types require explicit conversions.

    fn main() -> void {
        let n: i64 = to_i64(42);
        print(-n);
        print(concat("Result: ", to_str(2 * 21)));
        print(1.5 + 2.0);
        print(true && (1 < 2));
    }

## Types & operators

<div class="table-scroll">

| Type        | Meaning                                    | Behavior                                                                                                |
|-------------|--------------------------------------------|---------------------------------------------------------------------------------------------------------|
| u64         | Unsigned 64-bit integer                    | Wrapping +, −, × modulo 2⁶⁴; checked division and remainder.                                            |
| i64         | Signed 64-bit integer                      | Checked arithmetic, negation, division and conversion; general functions only.                          |
| f64         | 64-bit floating point                      | Strict compiler ordering by default; ordinary IEEE-style floating-point behavior on supported hardware. |
| bool        | true or false                              | Logical operations and equality.                                                                        |
| str         | Immutable NUL-free byte string             | UTF-8 literals; equality, + and concat; lengths are bytes, not Unicode code points.                        |
| u64s / f64s | Managed fixed-length numeric array handles | Zero-initialized, checked indexing, reference-like aliasing.                                            |
| sqlite      | Managed persistent SQLite session          | Closes when its last reference is released; uncommitted transactions roll back.                         |
| stmt        | Managed reusable SQLite statement          | Retains the connection, supports typed parameter binding and checked row access.                        |
| void        | No result                                  | Function return type only.                                                                              |

</div>

<div class="table-scroll">

| Precedence (high → low) | Operators   |
|-------------------------|-------------|
| Unary                   | `!` `-` `~` |
| Multiplicative          | `* / %`     |
| Additive                | `+ -`       |
| Shift                   | `<< >>`     |
| Order                   | `< <= > >=` |
| Equality                | `== !=`     |
| Bitwise AND             | `&`         |
| Bitwise XOR             | `^`         |
| Bitwise OR              | `|`         |
| Logical AND             | `&&`        |
| Logical OR              | `||`        |

</div>

Binary operand types must match. Only u64/i64 have remainder; bool supports equality and logical operations; str supports equality, inequality and concatenation with + or `concat`. Array, SQLite session and statement handles cannot be compared. Bitwise operations require u64; shift counts are reduced modulo 64, preventing undefined oversized shifts. Kernel mode is a restricted subset: no integer division or remainder, strings or signed values.

### Array example

    fn main() -> void {
        let data = array_u64(4);
        var i = 0;
        while (i < size_u64(data)) {
            set_u64(data, i, i * i);
            i = i + 1;
        }
        print(get_u64(data, 3));
    }

Indexing out of range traps with a diagnostic instead of reading or writing outside the array. Copying an array handle does not clone its contents.

## Standard library

<div class="table-scroll">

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

</div>

File errors, parse errors and unavailable database operations terminate with a runtime diagnostic. No exception handling, asynchronous I/O or streaming file APIs are implemented yet.

## Extended standard library

The standard library includes a broad set of native APIs. The complete signature list is also available offline from the native compiler with `aevc stdlib`.

### Strings and text

Strings are NUL-free byte strings. Positions and lengths are bytes; case conversion and whitespace trimming are ASCII-only. Slice and repeat bounds are checked. Search returns UINT64_MAX when absent. Replacement is nonoverlapping and rejects an empty pattern. Single-byte repetition and one-byte-to-one-byte replacement use specialized linear writes into a managed destination.

<div class="table-scroll">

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

</div>

### Conversions and mathematics

Integer conversions reject overflow. Float-to-integer truncates toward zero after range checks; integer-to-f64 may lose precision. Parsing rejects nonfinite or out-of-range values. Math functions follow IEEE/libm behavior, including nonfinite results for invalid domains. Bit leading/trailing zero count returns 64 on zero.

<div class="table-scroll">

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

</div>

### Arrays and numerical algorithms

A half-open range such as `for i in 0..len(values)` (or `range(len(values))`) over an immutable array descriptor proves that the direct `values[i]` index is valid. Both reads and writes can lower to direct access inside that specific loop; the same array's elements remain mutable. Mutable descriptors, different arrays, computed indices such as `i+1`, and arbitrary indices retain their normal runtime checks.

Fill and sort mutate the referenced array; clone and slice allocate independent managed buffers. Search expects sorted ascending u64s and returns the first matching index or UINT64_MAX. Lower and upper bounds return insertion positions in the range [0, length]: the first index with value >= or > the search key, respectively. Unsigned sorting uses allocation-free MSD radix partitioning for arrays of at least 1,024 elements and typed introsort for smaller spans; f64 uses typed introsort. For a large span whose keys differ in only one byte, the unsigned sorter reconstructs values from the histogram, preserving the remaining bytes exactly. Introsort has bounded recursion and heapsort fallback. Sum u64 wraps, strict f64 accumulation is sequential, and dot checks equal lengths. f64 sort requires all elements finite.

<div class="table-scroll">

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

</div>

### Filesystem and system

File operations use host permissions. file_exists/dir_exists distinguish regular files/directories. dir_create is nonrecursive; returns false for an existing directory. file_remove deletes a file, or returns false when missing; it does not recursively delete directories. path_join expects relative second paths, does not confine to a sandbox. Clocks report wall time in milliseconds or monotonic nanoseconds, not CPU time. Sleep is bounded to one day.

<div class="table-scroll">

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

</div>

### JSON

JSON inputs limited to 16 MiB and nesting 64. UTF-8 and Unicode escapes checked. json_get/json_index return raw JSON fragments; use json_string to decode strings. json_has is object membership, json_length is array length. Object lookup uses first matching key. JSON strings containing NUL cannot be decoded into str. Numeric embeddings return f64s.

<div class="table-scroll">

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

</div>

### HTTP and native LLM APIs

Dynamically loads native libcurl. HTTP/HTTPS only, no redirects, TLS verification enabled. Empty token for unauthenticated local HTTP; bearer credentials require HTTPS. Non-2xx, timeout or invalid format fails with a diagnostic. JSON/response cap 16 MiB, timeout 1–300000 ms. Chat and embeddings call separate model services, not an embedded inference engine.

<div class="table-scroll">

| Signature                                    | Purpose                                                       |
|----------------------------------------------|---------------------------------------------------------------|
| `http_get(str, str, u64) -> str`             | GET(url, token, timeout)                                      |
| `http_post_json(str, str, str, u64) -> str`  | POST(url, token, JSON body, timeout)                          |
| `llm_chat(str, str, str, str, u64) -> str`   | Compatible chat(endpoint, token, model, prompt, timeout)      |
| `ollama_chat(str, str, str, u64) -> str`     | Ollama chat(endpoint, model, prompt, timeout)                 |
| `llm_embed(str, str, str, str, u64) -> f64s` | Compatible embeddings(endpoint, token, model, input, timeout) |
| `ollama_embed(str, str, str, u64) -> f64s`   | Ollama embeddings(endpoint, model, input, timeout)            |

</div>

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

## Multi-file projects

Place imports before declarations. A project consists entirely of function modules or entirely of kernel modules. Imported declarations participate in the same project-wide namespace; forward function references are supported. Each file is imported once, independent of how many paths reference it.

    // main.aev
    import "lib/math.aev";
    fn main() -> void {
        print(square(12));
    }

    // lib/math.aev (separate file)
    fn square(x: u64) -> u64 { return x * x; }

    ./aevc check examples/project/main.aev
    ./aevc build examples/project/main.aev -o build/project
    ./build/project

Imports resolve relative to the importing file; use forward slashes and the .aev extension. Relative parent paths are permitted only within the entry file's directory. Absolute paths, symlink escapes, cycles and mixed module kinds are rejected. Limits: 128 files, 32 nesting levels, 2 MiB aggregate source, 250,000 tokens. Duplicate declarations are errors. No external package resolution or separate namespaces are implemented yet. For kernel/function combinations, use `--kernels FILE.aev` (repeatable).

## Fused array maps

Array-returning kernels compute one output per input position. The compiler fuses expressions into a loop, broadcasts scalar arguments, reuses common eager expressions and provides optional parallel chunks. Strict floating-point maps preserve per-element evaluation; reductions within array expressions remain prohibited.

    kernel affine(x: f64[], scale: f64, shift: f64) -> f64[] {
        return x * scale + shift;
    }
    kernel mix(x: u64[], y: u64[]) -> u64[] {
        return (x ^ y) * 3;
    }

### Compose reusable maps

A map declared earlier in the kernel module can be called within a later kernel expression. The compiler substitutes its typed expression graph rather than allocating its result. The vector arguments must match declared vector element types; scalar arguments must match scalar types. Vector inputs to the outer kernel still have equal lengths. Composition is a lazy element expression, not a call to a managed application function. Reduction-returning kernels, forward references, recursion and reduced arguments are rejected. Expansion is bounded by the compiler's graph and nesting limits.

```aevrix
kernel revenue(price: u64[], quantity: u64[]) -> u64[] {
    return price * quantity;
}
kernel mask_region(value: u64[], region: u64[], wanted: u64) -> u64[] {
    return select(region == wanted, value, 0);
}
kernel region_revenue(price: u64[], quantity: u64[], region: u64[], wanted: u64) -> u64 {
    return sum(mask_region(revenue(price, quantity), region, wanted));
}
```

The final reduction walks the input once and does not create revenue or mask arrays. Both C and LLVM kernel backends support composition. Strict floating-point kernels retain their chosen order and do not enable fast math. Separate calls from a general application still materialize the returned arrays; composition only occurs within a kernel expression.

```sh
aevc run examples/composed_pipeline.aev --kernels examples/composed_kernels.aev --backend llvm --release
```

Expected output: 110, then 0, 20, 0, 200 on separate lines.

### General application integration

    fn main() -> u64 {
        let a = array_u64(4);
        let b = array_u64(4);
        for (i in range(0, 4)) {
            set_u64(a, i, i);
            set_u64(b, i, 7);
        }
        let result = mix(a,b);
        print_u64(get_u64(result, 0));
        print_u64(get_u64(result, 3));
        return 0;
    }

    ./aevc build examples/array_pipeline.aev --kernels examples/maps.aev --threads 4 -o build/pipeline
    ./build/pipeline
    # 21
    # 12

Managed numeric results are freshly allocated and automatically released. The general language uses u64s and f64s handles; boolean array parameters/results are supported only in standalone C-compatible kernel modules.

### Native ABI

    int av_mix(const uint64_t *a, size_t na, const uint64_t *b, size_t nb, uint64_t *out, size_t nout);

All lengths including output must match. Input arrays may alias each other but the output must not overlap any input (even partially); AV_OVERLAP is returned before writing. Zero-length maps accept null pointers and perform no work. All pointers must designate valid allocated ranges and remain alive for the call. The worker count is a maximum: active workers = min(cap, rows / minimum chunk size), using integer division. Maps, relaxed f64 and compound unsigned reductions (at least four reachable vector operations) dispatch at min(cap, 4) active workers or more, and require at least two. Cheaper unsigned reductions require the full cap. Minimum chunk size is 65,536 on macOS/Windows and 262,144 on other platforms. This retains a conservative dispatch floor while allowing higher caps to use smaller batches. Use `--threads 1` or benchmark the worker count on your machine.

## Data-parallel kernels

Kernels are optional native compute modules for typed arrays. A kernel accepts scalar values, vectors or both, and returns a scalar or an array. Vector expressions are lazy and fused: intermediates do not allocate arrays.

    kernel dot(left: f64[], right: f64[]) -> f64 {
        return sum(left * right);
    }

    kernel count_large(data: u64[], threshold: u64) -> u64 {
        return count(data > threshold);
    }

    kernel moments(data: u64[]) -> u64 {
        return sum(data) + sum(data * data);
    }

- `u64[]`, `f64[]`, and `bool[]` are accepted in standalone kernel modules; general-program integration supports u64/f64 array handles.
- `let` introduces a typed lazy expression; `return` supplies a scalar reduction result or an array map result. Scalars broadcast across vectors; reductions cannot broadcast back into vector expressions.
- `sum(vector)` accumulates numeric values. `count(bool_vector)` counts true elements. `select(mask, yes, no)` selects between matching branch types, with broadcasting.
- Multiple reductions over equal-size arrays share one traversal. Structurally identical reductions are reused. All vector lengths must match.
- Compound unsigned reductions use the adaptive worker policy; cheaper unsigned reductions preserve the full-cap dispatch threshold. Partial sums combine modulo 2⁶⁴. Strict f64 reductions keep sequential order. Explicit `--fast-math` enables reassociation and parallel f64 reductions for large inputs; choose it only when your application accepts numeric tolerance. Shared eager kernel expressions are materialized once per element when beneficial; lazy select branches are not hoisted.

### Use a kernel from an Aevrix executable

    fn main() -> void {
        let data = array_u64(4);
        set_u64(data, 0, 1);
        set_u64(data, 1, 2);
        set_u64(data, 2, 3);
        set_u64(data, 3, 4);
        print(moments(data));
    }

    ./aevc build examples/hybrid.aev -o build/hybrid --kernels examples/analytics.aev --threads 4 --native
    ./build/hybrid
    # 40

### C ABI

    ./aevc build examples/analytics.aev -o build/analytics.so --threads 4

The generated header declares a symbol prefixed with `av_` for each kernel. Each array parameter becomes pointer + length, scalars retain their matching C type; scalar kernels end with an output pointer; map kernels end with an output pointer and length. Return status is AV_OK (0), AV_NULL (1), AV_LENGTH (2), AV_OVERLAP (3, map output alias), or AV_RANGE (4, byte-size overflow). Callers must provide valid ranges; the ABI cannot determine if a non-null foreign pointer actually points to allocated storage.

## Database connectors

Database support is a standard library feature rather than a requirement for using the language. The native adapters load separately installed client libraries; the optional bridge enables broader database compatibility without binding the entire language to Python.

<div class="table-scroll">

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

</div>

The connector verification column refers to [the completed CI run for compiler revision 2585a59](https://github.com/pondix/Aevrix/actions/runs/53346818225); the new fixture scenarios are compile-checked, not live-certified for every network driver.

### SQL API

    db_exec(driver: str, connection: str, sql: str, parameter: str) -> u64
    db_scalar(driver: str, connection: str, sql: str, parameter: str) -> str
    db_exec0(driver: str, connection: str, sql: str) -> u64
    db_scalar0(driver: str, connection: str, sql: str) -> str
    db_command(driver: str, connection: str, command: str) -> str

Use exec for statements without result sets; use scalar for the first column of the first row. Single SQL parameter is bound as text; use explicit database casting where needed. Affected-row counts are returned when available; the ClickHouse command adapter returns zero because affected-row counts are not exposed. Empty/NULL/binary scalar results fail. Each one-shot db\_\* SQL call opens and closes its own connection. The persistent SQLite prepared API additionally supports multiple typed parameters and row iteration. Use a persistent database file for one-shot SQLite, or the new scoped SQLite session API for in-memory databases and transactions.

### SQLite: transactional order processing

The [complete executable tutorial](../examples/database.aev) creates a disposable database, uses a reused typed prepared statement for an atomic batch, rolls back a cancelled update and streams a grouped report. Use a fresh path; the program intentionally fails rather than overwriting an existing fixture table.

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

Expected report: customer 10 has 16,500 paid cents; customer 20 has 6,500; the paid count is three. See [fixture setup and all connector tutorials](examples/Database-Examples.md).

### Persistent native client sessions

Use the [native SQL connection and streaming API](VALUE-TYPES-AND-SQL.md#persistent-native-sql) with PostgreSQL, MySQL and MariaDB. SQLite has its own persistent statement API below.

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

Create the [tutorial fixtures](DATABASE-FIXTURES.md) first. The example runs a read-only report on a persistent native session:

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

<div class="callout warn">

The one-shot adapters shown here open a connection per call; SQLite supports typed persistent prepared statements, and PostgreSQL, MySQL and MariaDB support the [native SQL connection and streaming API](VALUE-TYPES-AND-SQL.md#persistent-native-sql). Bridge operations run a subprocess and client connection per call. Use trusted query templates and parameters; never execute arbitrary SQL or database commands supplied by public web users. Consult the commit-specific live-service evidence. Configure appropriate client deadlines, TLS, credentials and failure-path tests for your deployment. For meaningful scenario tests, use the [complete database tutorials and fixtures](examples/Database-Examples.md).

</div>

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

<div class="table-scroll">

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

</div>

Parameter indexes are 1-based, result indexes 0-based. Bind every parameter explicitly; use contiguous parameters (ordinary ? placeholders recommended). The runtime rejects wrong indexes, missing bindings, binding while stepping, invalid result types, multiple SQL statements, and access without a current row. A prepared statement has at most 32,766 parameter slots; SQL and text arguments are bounded to 16 MiB. Use transactions for bulk writes. Errors terminate the program and finalize owned statements. The API does not expose BLOB values or asynchronous execution.

## Web applications

Compile a general function program into a native CGI executable. The operating system or web server starts one program per request. Request metadata is provided as environment variables. Response headers and body are written to stdout.

    fn main() -> void {
        if (env("PATH_INFO") == "/health") {
            write("Status: 200 OK\r\nContent-Type: application/json\r\n\r\n");
            print("{\"status\":\"ok\"}");
        } else {
            write("Content-Type: text/plain; charset=utf-8\r\n\r\n");
            print("Hello from Aevrix");
        }
    }

    ./aevc build examples/web.aev -o build/web.cgi
    python3 web/serve.py build/web.cgi
    curl http://127.0.0.1:8080/health

On Windows, use `build/web.exe` and `python web/serve.py build/web.exe`. The adapter listens on loopback only, limits request body size and application duration, and is for development. It is not a production HTTP server. Standard CGI metadata includes REQUEST_METHOD, PATH_INFO, QUERY_STRING, CONTENT_TYPE and CONTENT_LENGTH; use `read_stdin` for a bounded body.

### General web server deployment

Deploy a compiled executable behind a CGI-capable web server (for example Apache with its CGI module enabled). See `web/apache-example.conf` for a mapping to a restricted executable directory. Use an unprivileged user, trusted configuration, web-server TLS, request limits, secret management and appropriate sanitization. Native FastCGI, in-process async HTTP/routing, built-in TLS and sessions are future work. A bounded WSGI adapter is included for standard application-server hosting.

### WSGI application-server deployment

    python3 -m pip install -r requirements-web.txt
    export AEVRIX_WEB_PROGRAM="$PWD/build/web.cgi"
    export AEVRIX_WEB_TIMEOUT=5
    export AEVRIX_WEB_CONCURRENCY=8
    waitress-serve --listen=127.0.0.1:8080 --call web.wsgi:from_env

Behind a maintained reverse proxy/TLS stack, the adapter executes a trusted CGI program per request. It limits body size to 1 MiB, output to 2 MiB, subprocess duration and concurrent execution; malformed CGI responses are rejected. Local adapter tests passed. The external WSGI server and real production deployment require environment-specific testing. Never expose the compiler or arbitrary untrusted executables through this adapter.

## Built-in AI for developers and applications

Aevrix has a native coding assistant and runtime integration with an external Ollama or OpenAI-compatible inference service. Python is not required. The model service remains separately installed or containerized; supported model IDs depend on the configured service.

### Local developer assistant (Ollama)

    ollama list # choose an installed model
    export AEVRIX_AI_MODEL='YOUR_INSTALLED_MODEL'
    aevc ai develop "Write a CLI that validates JSON" -o validator.aev
    aevc ai suggest validator.aev --focus "Review speed and error handling"
    aevc ai evolve validator.aev -o validator-improved.aev
    aevc check validator-improved.aev
    aevc ai explain validator.aev
    aevc ai fix broken.aev -o repaired.aev

Default endpoint: `http://127.0.0.1:11434/api/chat`. A code-capable model must already be installed in Ollama. Aevrix checks each generated draft and sends compiler diagnostics back to the model up to three total requests by default (`--attempts 1..5`). `generate` aliases `code`. Repeat `--context FILE.aev` to explicitly share modules; `--benchmark FILE.json` supplies measured data to suggest/improve. Existing files are never overwritten and generated code is not executed. The develop/evolve workflows add bounded reviewer feedback, optional --review-model and a new Markdown report beside each draft. The last checked draft is retained if a revision fails. Optional paired program comparisons require explicit execution consent. See [AI coding and optimization](AI-CODING.md) for options, scoped imports and verification.

### Compatible remote API

    export AEVRIX_AI_PROVIDER=openai
    export AEVRIX_AI_ENDPOINT='https://your-provider.example/v1/chat/completions'
    export AEVRIX_AI_MODEL='YOUR_MODEL'
    # Set AEVRIX_AI_API_KEY securely in your environment.
    aevc ai generate "Write a numerical CLI" -o calc.aev

PowerShell equivalents use `$env:AEVRIX_AI_MODEL = "YOUR_MODEL"` and similarly for the other environment variables. CLI options: `--provider ollama|openai`, `--endpoint URL`, `--model MODEL`, `--timeout-ms N`. Token from environment only. Never embed tokens in source. Remote endpoints receive the input source and prompt.

### AI directly in your application

    // Run: ./chat MODEL "your prompt"
    // Requires an already-running local or private-network Ollama service.
    fn main() -> void {
        let endpoint = env("AEVRIX_AI_ENDPOINT");
        var url = "http://127.0.0.1:11434/api/chat";
        if (length(endpoint) > 0) { url = endpoint; }
        print(ollama_chat(url, arg(1), arg(2), 120000));
    }

    aevc build examples/ai_chat.aev -o chat --release
    ./chat YOUR_MODEL "Explain a binary search."

### Embeddings in native numeric arrays

    // Local Ollama endpoint /api/embed and an installed embedding model.
    fn main() -> void {
        let v = ollama_embed("http://127.0.0.1:11434/api/embed", arg(1), arg(2), 120000);
        print(size_f64(v));
        print(math_sqrt(dot_f64(v, v)));
    }

Use distinct compatible embedding models and full embedding endpoints. Native `f64s` returns support dot product and kernels for numerical processing. Compatible chat and embeddings also use the `llm_chat` and `llm_embed` APIs with a token. See the full native API reference.

<div class="callout">

Dependencies: native libcurl with TLS support, an available model service and installed model. Configure an absolute AEVRIX_CURL_LIBRARY path when needed. Responses are synchronous text or embeddings; streaming, tools, images and embedded inference are not yet implemented. AI protocol tests use a local mock service: live model quality, latency and Docker execution remain unverified.

</div>

## Docker developer workflow

The source release contains a compiler-only Dockerfile and a private-network Compose workflow with Ollama. No host model API port is published. Choose a model before downloading; model licenses, RAM and disk requirements vary. The generated source and compiled Linux applications are written to `work/`.

    export AEVRIX_UID=$(id -u)
    export AEVRIX_GID=$(id -g)
    export AEVRIX_AI_MODEL='YOUR_INSTALLED_MODEL'
    docker compose up -d ollama
    docker compose exec ollama ollama pull "$AEVRIX_AI_MODEL"
    docker compose --profile developer build aevrix
    docker compose --profile developer run --rm aevrix ai generate "Write a JSON CLI" -o cli.aev
    docker compose --profile developer run --rm aevrix check cli.aev
    docker compose --profile developer run --rm aevrix build cli.aev --release
    # Review the source before running:
    docker compose --profile developer run --rm --entrypoint /work/cli aevrix
    docker compose down

For Windows PowerShell, set the model with `$env:AEVRIX_AI_MODEL = "YOUR_MODEL"`; the Compose user defaults to 1000:1000, and ownership depends on your host's Docker setup. Set AEVRIX_UID/GID on Unix to match the bind-mounted workspace. Set OLLAMA_IMAGE to a pinned tested image digest for reproducibility. Docker configuration is included but not executed here. The resulting binaries are Linux binaries for the container architecture, not host macOS/Windows executables.

### Compiler container only

    docker build -t aevrix:local .
    docker run --rm -v "$PWD/work:/work" aevrix:local --version

For deployment copy a target-compatible executable to the appropriate server or container. Install only the native client libraries your application uses.

## Performance & benchmarks

Recorded native runtime measurements on the supplied Linux x86_64 execution environment using GCC, 5,000,000 rows, 11 randomized-order timing rounds per workload, median wall-clock time, with correctness checks against independent arithmetic and identical compiler optimization settings. Each implementation uses the same input arrays. The materialized C baselines receive preallocated scratch space; allocation is not timed. Array-map outputs are fully checked against independent arithmetic before timing; sampled outputs are checked on each timed call. General-program allocation overhead is not included in C ABI kernel timings.

<div class="chart">

### Filtered aggregate — median milliseconds

Lower is better. Four workers only where explicitly labelled.

<div class="barrow">

Aevrix

<div class="bartrack" aria-hidden="true">

<div class="bar val" style="width:59.162%">

</div>

</div>

13.707 ms

</div>

<div class="barrow">

Aevrix 4 workers

<div class="bartrack" aria-hidden="true">

<div class="bar av" style="width:57.586%">

</div>

</div>

13.342 ms

</div>

<div class="barrow">

C 4 workers

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:50.131%">

</div>

</div>

11.615 ms

</div>

<div class="barrow">

C hand-fused

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:55.351%">

</div>

</div>

12.824 ms

</div>

<div class="barrow">

C materialized

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:100.000%">

</div>

</div>

23.168 ms

</div>

</div>

<div class="chart">

### Moments reduction — median milliseconds

Lower is better. Four workers only where explicitly labelled.

<div class="barrow">

Aevrix

<div class="bartrack" aria-hidden="true">

<div class="bar val" style="width:56.297%">

</div>

</div>

4.188 ms

</div>

<div class="barrow">

Aevrix 4 workers

<div class="bartrack" aria-hidden="true">

<div class="bar av" style="width:43.536%">

</div>

</div>

3.239 ms

</div>

<div class="barrow">

C 4 workers

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:38.877%">

</div>

</div>

2.892 ms

</div>

<div class="barrow">

C hand-fused

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:82.893%">

</div>

</div>

6.166 ms

</div>

<div class="barrow">

C separate

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:100.000%">

</div>

</div>

7.439 ms

</div>

</div>

<div class="chart">

### Integer mixing — median milliseconds

Lower is better. Four workers only where explicitly labelled.

<div class="barrow">

Aevrix

<div class="bartrack" aria-hidden="true">

<div class="bar val" style="width:100.000%">

</div>

</div>

3.570 ms

</div>

<div class="barrow">

Aevrix 4 workers

<div class="bartrack" aria-hidden="true">

<div class="bar av" style="width:61.747%">

</div>

</div>

2.205 ms

</div>

<div class="barrow">

C 4 workers

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:73.548%">

</div>

</div>

2.626 ms

</div>

<div class="barrow">

C hand-fused

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:92.638%">

</div>

</div>

3.308 ms

</div>

</div>

<div class="chart">

### Strict f64 dot product — median milliseconds

Lower is better. Four workers only where explicitly labelled.

<div class="barrow">

Aevrix strict

<div class="bartrack" aria-hidden="true">

<div class="bar val" style="width:95.039%">

</div>

</div>

6.255 ms

</div>

<div class="barrow">

C strict

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:100.000%">

</div>

</div>

6.581 ms

</div>

</div>

<div class="chart">

### Relaxed f64 dot product — median milliseconds

Lower is better. Four workers only where explicitly labelled. Relaxed arithmetic is compared separately.

<div class="barrow">

Aevrix relaxed

<div class="bartrack" aria-hidden="true">

<div class="bar val" style="width:100.000%">

</div>

</div>

4.516 ms

</div>

<div class="barrow">

Aevrix relaxed 4 workers

<div class="bartrack" aria-hidden="true">

<div class="bar av" style="width:62.644%">

</div>

</div>

2.829 ms

</div>

<div class="barrow">

C relaxed

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:97.730%">

</div>

</div>

4.414 ms

</div>

<div class="barrow">

C relaxed 4 workers

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:69.423%">

</div>

</div>

3.135 ms

</div>

</div>

<div class="chart">

### Fused integer array map — median milliseconds

Lower is better. Four workers only where explicitly labelled.

<div class="barrow">

Aevrix

<div class="bartrack" aria-hidden="true">

<div class="bar val" style="width:67.467%">

</div>

</div>

21.022 ms

</div>

<div class="barrow">

Aevrix 4 workers

<div class="bartrack" aria-hidden="true">

<div class="bar av" style="width:33.880%">

</div>

</div>

10.557 ms

</div>

<div class="barrow">

C hand-fused

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:68.017%">

</div>

</div>

21.193 ms

</div>

<div class="barrow">

C 4 workers

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:40.850%">

</div>

</div>

12.728 ms

</div>

<div class="barrow">

C materialized

<div class="bartrack" aria-hidden="true">

<div class="bar" style="width:100.000%">

</div>

</div>

31.159 ms

</div>

</div>

Backend: cc (Debian 14.2.0-19) 14.2.0 · x86_64 · strict flags: `-std=c11 -O3 -ffp-contract=off -fPIC -march=native -pthread` · relaxed flags: `-std=c11 -O3 -ffp-contract=off -fPIC -march=native -ffast-math -pthread`. Actual results: [benchmark.json](../bench/result.json).

<div class="callout">

**Interpretation:** Aevrix's loop fusion and thread generation reduce programmer work and can accelerate multi-pass workloads. Hand-optimized C with equivalent fusion and parallelism is a stronger baseline and performs close to the generated code. The measured results vary by workload, algorithm, and worker count; several sequential C comparisons are faster. Compare the equivalent implementations in the benchmark data.

</div>

### Reproduce execution measurements

    python3 bench/run.py --rows 5000000 --rounds 11 --json build/benchmark.json

Use `--portable` to disable host-specific instruction flags. C parallel variants default to the platform full-cap dispatch threshold (65,536 rows per worker on macOS/Windows, 262,144 elsewhere). Override with `--c-min-rows 1048576` to reproduce the historical policy. Adaptive Aevrix may use fewer workers. The release includes the full benchmark C source, Aevrix sources, benchmark runner, checksums and machine-specific results. For repeatability, avoid simultaneous workloads and run multiple trials on the same machine. The benchmark runner requires enough RAM for the selected row count.

### Optimization controls

Prefer `--release` for local native executables and libraries, optionally add `--lto`. Choose worker counts appropriate to the CPU and workload; threads may hurt small or memory-bandwidth-bound kernels. Keep strict floating-point mode unless your algorithm permits reassociation. The backend uses `-O3` and, when selected, host-specific vectorization/code generation.

## Stability & diagnostics

Aevrix avoids several categories of mistakes in ordinary C by design, but it does not yet provide a fully verified memory-safety model. General programs have no raw pointer syntax; native runtime functions and foreign callers are still a trusted boundary.

<div class="cardgrid">

<div class="card">

### Compile-time checks

Static typing, compatible operator operands, immutable bindings, function arity, return types and vector expression constraints.

</div>

<div class="card">

### Runtime checks

Array bounds, division and signed overflow, numeric parsing, file errors, memory budget and database result checks.

</div>

<div class="card">

### Deterministic semantics

Left-to-right general evaluation, short-circuiting logic; strict f64 reduction order; exact modulo unsigned parallel reduction.

</div>

<div class="card">

### Diagnostic builds

Use address and undefined-behavior sanitizers through a compatible host compiler. Some environments restrict these tools.

</div>

</div>

### Memory behavior and resource limits

Managed strings, numeric arrays and SQLite sessions and prepared statements use exact reference counts with compiler-generated cleanup at scope exit, assignment, return, break and continue. A borrowed string literal or environment value is never freed. Aliasing preserves the allocation until the last reference is released; no cycle-forming managed types exist in this release. The termination cleanup list is a fallback, not the normal allocation lifecycle. Default managed-allocation budget: 512 MiB, configurable in bytes via `AEVRIX_MEMORY_LIMIT`. `memory_live()` and `memory_peak()` report managed bytes including metadata. This is not a limit on native libraries, stack, thread memory or OS resources. Function depth is capped by `AEVRIX_MAX_CALL_DEPTH` (default 1024, 1–4096). Excess recursion fails predictably, but arbitrary foreign code or an enormous stack frame can still exhaust stack space. The runtime of general programs is single-threaded; native compute kernels can run workers without touching managed ownership state.

    AEVRIX_MEMORY_LIMIT=67108864 ./build/hello
    ./aevc build examples/hello.aev -o build/hello-debug --sanitize
    ./build/hello-debug

Use OS isolation for untrusted programs. Neither compiler nor runtime is a security sandbox. Compiler source is limited to 2 MiB / 250,000 tokens, expanded kernel expressions and generated C are bounded to control runaway compilation. Linux x86-64 ASan/UBSan and LeakSanitizer passed for the specific tested commit in [qualification evidence](QUALIFICATION-EVIDENCE.md); sanitizer availability depends on the host. The benchmark is not an exhaustive performance, stability or security review.

## Compiler architecture

<div class="flow" aria-label="Compilation flow">

Aevrix source**→**Lexer / parser**→**Typed representation**→**Fusion / parallel scheduling**→**C11 backend**→**Native executable / library

</div>

The compiler frontend is implemented in C++17 and executes as a native program. The compiler invokes a compatible GCC/Clang C11 backend for general applications and can emit direct LLVM IR for typed compute kernels. The Python frontend is retained as a development reference, not called by the native compiler. Runtime C sources are embedded into the native compiler. General function expressions lower to sequenced C temporaries, allowing GCC/Clang to optimize while preserving evaluation semantics. Kernel ASTs support common reduction reuse, vector-expression fusion and compile-time selection of worker paths. Native runtime code handles OS integration, memory, I/O and database calls. No interpreter or bytecode VM is required for compiled native programs.

### Repository layout

    aevc                      compiler entry point
    aevc.cmd                  Windows launcher
    aevrix/compiler.py        kernel lexer, checker, codegen
    aevrix/general.py         general functions and lowering
    aevrix/cli.py             check, emit, build
    runtime/                  native runtime and DB bridge
    examples/                 runnable programs
    tests/                    automated regression checks
    bench/                    C baselines and measured reports
    web/                      CGI adapter and Apache example
    docs/                     Markdown language reference and tutorials
    wiki/                     GitHub Wiki pages

## Production release qualification

Run the platform-specific build and test commands from the complete source package.

    python3 verify.py
    python3 qualify.py --benchmark
    python3 qualify.py --production --evidence-dir collected-evidence

The local suite validates the compiler, ownership reclamation, native kernels, SQLite transactions, malformed input, web request boundaries and Markdown documentation. The strict gate requires matching source-digest evidence from Linux x86_64/ARM64, macOS Intel/Apple Silicon, and Windows x86_64/ARM64, every advertised live network connector, ASan/UBSan and LeakSanitizer, reproduced performance checks, and a human security/performance/release review. Receipts are unsigned and their origin must be verified by the release owner. No missing or skipped test is treated as passed. See the [qualification report](../tests/qualification.json) for blockers.

<div class="callout warn">

The release gate is evidence-based. Consult the qualification report and reproduce the checks on your platform; historical receipts are not proof for a changed source digest.

</div>

## Contributing & roadmap

Aevrix has one open-source distribution under Apache-2.0. Source and issue tracking are available in the [public repository](https://github.com/pondix/Aevrix). Before proposing performance changes, run the tests and compare equivalent semantics on the same hardware.

    python3 test.py
    python3 test.py --benchmark
    ./aevc emit examples/analytics.aev -o build/analytics.c --threads 4

### Next engineering milestones

- Run the platform CI matrix on real Windows, macOS, ARM64 and BSD hosts; expand fuzzing and sanitizer coverage.
- Improve optimizer cost models, target-specific SIMD, profile-guided optimization and workload-aware thread scheduling.
- Extend generic types, add remote package registry/version resolution, dynamic lists, ownership optimization and native async I/O.
- Live-test every database adapter, expand TLS configuration, connection pooling, transaction coverage and richer error handling.
- Benchmark against equivalent C, C++, Rust, Zig, Fortran and other implementations over compute, I/O, latency and allocation workloads.

Our engineering goal is reproducible performance gains on representative workloads, with correctness, stability and clear developer workflows.

## Value types and checked results

See [value classes, generic records, checked result propagation and native SQL](VALUE-TYPES-AND-SQL.md) for complete syntax and examples.

## Direct LLVM compute backend

See [LLVM-BACKEND.md](LLVM-BACKEND.md) for `--backend llvm`, `emit-ir`, SIMD selection, prerequisites and benchmarks. General programs and scalar-only kernels continue to use C11; hybrid programs may attach directly compiled compute kernels.

## Distributed compute

See [DISTRIBUTED-COMPUTE.md](DISTRIBUTED-COMPUTE.md) for native worker generation, local and SSH node configuration, input formats and limitations.
