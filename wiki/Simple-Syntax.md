# Simple syntax

Aevrix is statically typed and compiles to native code. These compact forms remove boilerplate without weakening the type checker or changing arithmetic, ownership or kernel ABI semantics.

## Hello

```aevrix
print("Hello, Aevrix!")
```

Save as hello.aev and run `aevc run hello.aev`.

## Functions

```aevrix
fn square(x) => x * x
fn add(a, b) => a + b
print(add(square(3), 4))
```

Omitted general-function parameter types are unsigned 64-bit (`u64`). An expression body `=> expression` returns `u64` unless a different result is declared using `-> TYPE`. This is a fixed default, not dynamic typing or inference from call sites. Existing typed and block forms still work, including:
```aevrix
fn half(x: f64) -> f64 => x / 2.0
fn label(name: str) -> str => "Hello, " + name
fn greet(name: str) -> void => print(label(name))
fn twice[T](x: T) -> T => x + x
greet("Nick")
print(half(8.0), twice[u64](10))
```

Block functions without an explicit return type return void. In expression bodies, start on the same line as the arrow; for multiline expressions, enclose the expression in parentheses. End the body with a newline or semicolon. All declarations precede executable statements.

## Variables

```aevrix
count := 0
count += 1
let label = "Count:"
print(label, count)
```

`:=` introduces a new mutable local with the inferred static type, equivalent to `var count = 0`. It never reassigns an existing declaration. The compiler rejects duplicate variables, assignments to undeclared names and changes to a variable's type. Use `let` for immutable bindings.

## Loops

```aevrix
fn square(x) => x*x

total := 0
for i in 1..6 {
    total += square(i)
}
print("Total:", total)

for i in 0..10 by 2 {
    print(i)
}
```

The first loop runs 1 through 5, so the total is 55. The second prints 0, 2, 4, 6, 8. Range endpoints are unsigned and the end is **exclusive**. Step defaults to 1; explicit step must be positive. Empty/reversed ranges produce no iterations. The bounds and step are evaluated once; overflow-safe stepped iteration is retained. The equivalent explicit forms are `range(1,6)` and `range(0,10,2)`.

Run the bundled example:
```sh
aevc run examples/tutorials/quick.aev --release
```

## Tasks and kernels

```aevrix
task square(n) => n*n
let job = spawn(square, 12)
print(await(job))
```

The task has the existing scalar-only restrictions. For separate typed compute-kernel files:

```aevrix
kernel total(data: u64[]) -> u64 => sum(data * data)
kernel scale(data: u64[]) -> u64[] => data * 2
```

Kernel parameter and result types remain explicit. Use a newline or semicolon after an expression body. Existing multi-statement kernel blocks use the explicit `let` and `return` syntax. Both forms produce the same checked native C or direct LLVM lowering.

## AI development

```sh
aevc ai develop "Write a CLI that sums unsigned integers using compact Aevrix syntax" -o sums.aev
aevc ai evolve sums.aev -o improved.aev
```

Configure your model first; see the AI coding guide. Generated code is compiler-checked, not executed automatically.

## Compatibility

Existing source continues to compile. Compact syntax is implemented by the native compiler; the optional legacy Python reference does not implement these new forms. Static checks, unsigned wrapping, signed overflow checks, strict floating point and deterministic cleanup are unchanged. The regression suite checks that equivalent compact and explicit programs generate byte-identical C and kernel IR.

---

[Home](Home) · [Examples](Examples-Index) · [Language reference](Language-Reference)
