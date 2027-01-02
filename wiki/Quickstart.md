# Quickstart: from source to executable

## 1. Bootstrap and confirm

On macOS/Linux, from the source root:

```sh
sh install.sh
export PATH="$PWD/bin:$PATH"
aevc --version
mkdir -p build
```

On Windows use `install.cmd` and the instructions in [Installation](Installation).

## 2. Write, check, run, build

Create a file `first.aev`:

```aevrix
fn square(n) => n * n
sum_of_squares := 0
for n in 1..6 {
    sum_of_squares += square(n)
}
print("Sum:", sum_of_squares)
```

```sh
aevc check first.aev
aevc run first.aev --release
aevc build first.aev -o build/first --release
./build/first
```

Expected output: `Sum: 55`. The end of the range is exclusive. `check` validates source; `run` compiles and executes; `build` creates a standalone native executable.

## 3. Work with data

```aevrix
let values = [5, 2, 9]
sort(values)
print(values[0], values[2], sum(values))
```

Expected output: `2 9 16`. Arrays are managed, and invalid indexing is checked. `sort` mutates the shared array; use `clone` if an independent copy is required.

## 4. Handle invalid input

```aevrix
let parsed = try_parse_u64("42")
if parsed.ok {
    print(parsed.value)
} else {
    print("Invalid number")
}
```

Expected output: `42`. Checked result records support explicit error paths, rather than implicit exceptions.

## 5. Native kernels

Run the bundled hybrid program and inspect the generated LLVM IR:

```sh
aevc run examples/hybrid.aev --kernels examples/analytics.aev --backend llvm --release
aevc emit-ir examples/analytics.aev -o build/analytics.ll
```

Expected program output: `40`. Direct LLVM requires a compatible LLVM/Clang installation; without that toolchain use default C lowering. See [LLVM backend](Performance-Backend).

## 6. Try an actual database program

```sh
aevc run examples/transactions.aev --release
```

Expected output:

```text
1
committed
```

The example uses a disposable in-memory SQLite session. A compatible SQLite runtime must be available. Learn typed statements and network clients in [Database reference](Database-Reference).

## 7. Learn by example

The full [tutorial catalog](Examples-Index) includes copy-ready source, commands, expected outputs and dependencies. `python3 examples/check_examples.py` checks the complete catalog. Choose [language reference](Language-Reference) when you need exact syntax, and [compiler CLI](Compiler-CLI) for build options.

---

[Home](Home) · [Examples](Examples-Index) · [Language reference](Language-Reference) · [Tutorial catalog](Examples-Index)
