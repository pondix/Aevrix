# Language reference: syntax, types and operators

This chapter is the detailed reference for general-purpose Aevrix syntax. Definitions and declarations precede top-level code. Use the existing native compiler for all current features.

## Syntax reference

See [advanced language](Advanced-Language) for complete advanced syntax, type rules, examples, async compute tasks and local packages. Use the native compiler for all current language features; the Python reference covers an earlier subset.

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
- See [simple syntax](Simple-Syntax) for additional examples and exact behavior. The explicit forms compile with the same checks.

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

---

[Home](Home) · [Examples](Examples-Index) · [Advanced language](Advanced-Language) · [Standard library](Standard-Library) · [Simple syntax](Simple-Syntax) · [Canonical repository reference](https://github.com/pondix/Aevrix/blob/main/docs/LANGUAGE-REFERENCE.md)
