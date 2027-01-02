# Advanced language

The native compiler supports the following features in addition to the earlier simple syntax. The reference Python compiler is retained for comparison with an earlier syntax subset; use the native aevc compiler for these features. All declarations (including struct and task) precede top-level executable statements. Imports precede declarations.

## Records (struct)

```aevrix
struct Product {
    name: str
    price: u64
    stock: u64
}

fn inventory_value(product: Product) -> u64 {
    return product.price * product.stock
}

var p = Product("Notebook", 12, 4)
p.stock += 2
print(p.name, inventory_value(p))
```

Fields are named, typed and initialized in declaration order. Structs have value-copy semantics; assigning or passing a struct copies its fields. Managed fields retain their existing lifetimes: strings are immutable, and array/dictionary/SQLite/task handles are shared references, not deep copies. When a function or block ends, retained managed fields are released. Read nested fields (e.g. `box.product.name`); direct field assignment is available on a mutable struct variable. To mutate a nested record, copy it into a mutable variable and assign it back. A struct's fields can refer to previously declared structs, including imported structs. Recursive/cyclic struct definitions, structural equality, methods and arbitrary type casts are not implemented. Limits: 128 struct declarations, 32 direct fields, 64 expanded leaf fields and nesting depth eight.

## Generics

```aevrix
fn twice[T](x: T) -> T {
    return x + x
}

print(twice[u64](21))
print(twice[str]("Hi"))
```

Specify concrete type arguments in square brackets. A generic declaration has one to four distinct type parameters; these identifiers are reserved for use as type placeholders in its declaration. The compiler specializes each distinct argument combination into a regular typed native function. Instances are checked using the same rules as ordinary functions; for example `twice[bool](true)` is invalid. Generic functions can call other generic functions using explicit type arguments and can recursively invoke a previously instantiated specialization. Unused generic bodies are not type-checked until instantiated. At most 128 specializations are generated per project; normal project limits apply. Generic records and statically dispatched value classes are covered in [value types and native SQL](Value-Types-and-SQL). Generic calls use explicit type arguments.

## Dictionaries

```aevrix
let stock = dict_u64()
stock["apples"] = 10
stock["apples"] += 2
print(stock["apples"], len(stock))
print(get(stock, "pears", 0))
assert(has(stock, "apples"))
assert(remove(stock, "apples"))
```

Construct a typed dictionary with `dict_u64()`, `dict_i64()`, `dict_f64()`, `dict_bool()` or `dict_str()`. Keys are strings; values must match the dictionary's type exactly. The dictionary is dynamically sized, reference-counted and memory-budgeted. Copies of handles share the underlying dictionary. The native hash table uses open addressing and resizes with a bounded load factor. Keys and string values are copied; retrieved strings are owned copies that remain valid after replacement/removal. No iteration order is promised. Hashing is not cryptographic or hardened against adversarial collision attacks.

| Operation | Meaning |
|---|---|
| `d[key] = value` or `put(d,key,value)` | Insert or replace. Mutation of a let-bound handle is allowed. |
| `d[key]` or `get(d,key)` | Return existing value; missing key is a fatal error. |
| `get(d,key,default)` | Return existing value or a same-type fallback without inserting it. |
| `has(d,key)` | Presence test. |
| `remove(d,key)` | Remove if present; return bool indicating removal. |
| `len(d)` | Number of live keys. |

Compound assignments evaluate the key and previous value before the right-hand expression; a missing key fails. Scalar arithmetic obeys the existing overflow rules. Dictionary capacity is additionally bounded at 16,777,216 slots; the configured memory budget can impose a smaller limit. Dictionaries cannot contain other handles or records as values. Use explicit helper names from `aevc stdlib` if a convenience name conflicts with a user-defined function.

## Recoverable errors

```aevrix
let result = try_parse_u64("42")
if result.ok {
    print(result.value)
} else {
    print("Invalid number")
}
```

`try_parse_u64(str) -> ParseU64` and `try_parse_i64(str) -> ParseI64` return records with `ok: bool` and a typed `value`. For malformed or out-of-range strings, ok is false and value is zero; an empty string is invalid. Signed parsing accepts an optional sign. There are no implicit casts or general exception handlers. The existing parse calls, invalid indexing, fatal I/O and allocation errors retain their fail-fast behavior. `try_await` below provides recoverable task errors.

## Native asynchronous compute tasks

```aevrix
task total(n: u64) -> u64 {
    var result = 0
    for i in range(n) { result += i }
    return result
}

let a = spawn(total, 1000000)
let b = spawn(total, 2000000)
print(await(a), await(b))
```

A `task` is a compiler-checked scalar function. It accepts up to eight scalar parameters and returns one of u64, i64, f64 or bool. It may call other task functions and use scalar expressions, variables, conditions, and loops. It cannot call ordinary functions, access strings or managed data, use I/O, or spawn another task. As a normal call it runs synchronously. `spawn(task_name, args...)` copies scalar arguments and starts one asynchronous native OS thread. The caller can perform other work before joining; `await(handle)` returns the typed result and reports task failure as a normal fatal runtime error. `try_await(handle)` joins and returns an explicit result record (`TaskResultU64`, `TaskResultI64`, `TaskResultF64`, `TaskResultBOOL`) with ok/value fields, false/zero on checked task failure. A completed task may be awaited repeatedly.

The last release of a task handle joins an unjoined worker; it is not cancellation. At most 32 unjoined workers per process. Workers have thread-local call-depth and checked arithmetic error state, no access to the shared managed allocator. They can run indefinitely if their code never terminates. This is asynchronous **computation**, not async networking, futures for arbitrary managed objects, an event loop or cancellation API. The compiler selectively links the task support and threads only for programs using spawn/await. For direct C builds of a task-using emitted program, link runtime/av_task.c and define AV_ENABLE_TASKS across all C compilation units; use -pthread on POSIX. Windows uses native CRT threads.

## Local native package manager

No network or Python needed for the package workflow. Run these from a new project directory (with aevc on PATH):

```sh
aevc pkg init my_project
aevc pkg add metrics /path/to/metrics.aev
aevc pkg list
aevc pkg check
aevc pkg run --release
aevc pkg build --release
```

The add command accepts an actual local declaration-only Aevrix entry file, follows its relative imports within its source root, checks the concrete source graph and vendors the .aev files in packages/NAME. It prints the exact import to put at the beginning of main.aev. The source must not define main or have top-level executable statements. Generics are checked on use. Names must begin with a letter/underscore, contain only letters/digits/underscore/hyphen, and be no longer than 64 characters. No existing project files or dependency directories are overwritten. `pkg remove NAME` deletes only the named managed dependency, not source imports; explicitly re-add to replace. Store aevrix.pkg, main.aev and packages/ in version control. The vendored source snapshot is local/offline; there is no remote package registry, signed package distribution, semver resolver or automatic dependency update.

See [coding examples](Examples-Index) for executable sample files and [the compiler reference](Language-Reference) for the full language and flags.

---

[Home](Home) · [Examples](Examples-Index) · [Value types and checked results](Value-Types-and-SQL) · [Projects and packages](Projects-and-Packages)
