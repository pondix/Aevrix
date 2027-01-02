# Language basics and CLI

[Back to examples](../EXAMPLES.md)

Run commands from the extracted Aevrix source repository root. Bootstrap once with `sh install.sh` (macOS/Linux) or `.\install.cmd` (Windows PowerShell, with a matching C/C++ toolchain installed). On macOS/Linux: `export PATH="$PWD/bin:$PATH"`; on Windows PowerShell: `$env:Path = "$PWD\bin;$env:Path"`. Make the output directory using `mkdir -p build` or `New-Item -ItemType Directory -Force build`. Windows x86-64 and ARM64 are native CI targets; see the qualification report for commit-specific results. Use the actual installed toolchain and optional client libraries from the platform guide. All examples compile without Python; the optional database bridge and development CGI adapter require Python.

### Compact everyday syntax

```aevrix
fn square(x) => x * x

total := 0
for i in 1..6 {
    total += square(i)
}
print("Total:", total)
```

Run `aevc run examples/tutorials/quick.aev --release`. Expected output: `Total: 55`. The shortcut forms are statically checked and lower to the same native code as the explicit forms.

### Local packages (native CLI)

From the repository root with aevc on PATH, create a disposable project inside build:
```sh
mkdir -p build/package-demo
cd build/package-demo
aevc pkg init demo
aevc pkg add metrics ../../examples/package-library/metrics.aev
aevc pkg list
```
In PowerShell use `New-Item -ItemType Directory -Force build/package-demo` instead of mkdir -p. Save the following as main.aev:
```aevrix
import "packages/metrics/metrics.aev"
print(total_price(12, 6))
```
Run `aevc pkg run --release` (expected output: 72). `aevc pkg check` checks the entry, `aevc pkg build --release` generates an executable, and `aevc pkg remove metrics` removes the vendored copy. Removing a dependency does not edit your source. The tool copies the complete local .aev import graph, never downloads packages, and does not overwrite existing dependencies. Keep aevrix.pkg and packages/ in version control for reproducible source snapshots. There is no remote registry or automatic version resolver .

### Hello world

A complete native program in one line; no main function or semicolon.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/hello.aev`

```aevrix
print("Hello, Aevrix!")
```

**macOS / Linux**

```sh
aevc check examples/tutorials/hello.aev
aevc build examples/tutorials/hello.aev -o build/hello --release
./build/hello
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/hello.aev
aevc build examples/tutorials/hello.aev -o build/hello.exe --release
.\build\hello.exe
```

**Expected output** (when prerequisites are met):

```text
Hello, Aevrix!
```


### Functions, recursion and range loops

Define a typed function, call it recursively and use a mutable accumulator. range(1, 6) excludes 6.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/functions.aev`

```aevrix
fn factorial(n: u64) -> u64 {
    if n < 2 { return 1 }
    return n * factorial(n - 1)
}

print(factorial(5))

var total = 0
for i in range(1, 6) {
    total += i
}
print(total)
```

**macOS / Linux**

```sh
aevc check examples/tutorials/functions.aev
aevc build examples/tutorials/functions.aev -o build/functions --release
./build/functions
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/functions.aev
aevc build examples/tutorials/functions.aev -o build/functions.exe --release
.\build\functions.exe
```

**Expected output** (when prerequisites are met):

```text
120
15
```


### Everyday language features

Use checked compound assignments, type-resolved array helpers, multi-value printing, explicit signed literals and stepped loops.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/modern.aev`

```aevrix
let prices = [10, 20, 30]
prices[1] += 5

var total = 0
for price in prices {
    total += price
}
assert(total == sum(prices), "incorrect total")
print("Items:", len(prices), "Total:", total)

var balance = -10i64
balance += 3i64
print("Balance:", balance)

for i in range(0, 7, 2) {
    print(i)
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/modern.aev
aevc build examples/tutorials/modern.aev -o build/modern --release
./build/modern
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/modern.aev
aevc build examples/tutorials/modern.aev -o build/modern.exe --release
.\build\modern.exe
```

**Expected output** (when prerequisites are met):

```text
Items: 3 Total: 65
Balance: -7
0
2
4
6
```


### Interactive terminal input

Type Nick at the prompt and press Enter. Input returns a string; assertions terminate on failure.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/interactive.aev`

```aevrix
let name = input("Your name: ")
assert(len(name) > 0, "name is required")
print("Hello,", name)
```

**macOS / Linux**

```sh
aevc check examples/tutorials/interactive.aev
aevc build examples/tutorials/interactive.aev -o build/interactive --release
./build/interactive
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/interactive.aev
aevc build examples/tutorials/interactive.aev -o build/interactive.exe --release
.\build\interactive.exe
```

**Expected output** (when prerequisites are met):

```text
Your name: Hello, Nick
```


### Records and field updates

Define a value-type struct, construct it, update a mutable field and pass it to a typed function.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/records.aev`

```aevrix
struct Product {
    name: str
    price: u64
    stock: u64
}

fn inventory_value(product: Product) -> u64 {
    return product.price * product.stock
}

var product = Product("Notebook", 12, 4)
product.stock += 2
print(product.name, inventory_value(product))
```

**macOS / Linux**

```sh
aevc check examples/tutorials/records.aev
aevc build examples/tutorials/records.aev -o build/records --release
./build/records
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/records.aev
aevc build examples/tutorials/records.aev -o build/records.exe --release
.\build\records.exe
```

**Expected output** (when prerequisites are met):

```text
Notebook 72
```


### Statically specialized generic functions

Explicit type arguments specialize a generic function to each concrete type; the compiler type-checks each instance.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/generics.aev`

```aevrix
fn twice[T](x: T) -> T {
    return x + x
}

print(twice[u64](21))
print(twice[f64](2.5))
print(twice[str]("Hi"))
```

**macOS / Linux**

```sh
aevc check examples/tutorials/generics.aev
aevc build examples/tutorials/generics.aev -o build/generics --release
./build/generics
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/generics.aev
aevc build examples/tutorials/generics.aev -o build/generics.exe --release
.\build\generics.exe
```

**Expected output** (when prerequisites are met):

```text
42
5
HiHi
```


### Recoverable parsing errors

Inspect .ok before .value on a parsing result instead of terminating the process when the input is invalid.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/results.aev`

```aevrix
let good = try_parse_i64("-42")
if good.ok {
    print("Value:", good.value)
}

let bad = try_parse_u64("not a number")
if !bad.ok {
    print("Invalid number")
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/results.aev
aevc build examples/tutorials/results.aev -o build/results --release
./build/results
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/results.aev
aevc build examples/tutorials/results.aev -o build/results.exe --release
.\build\results.exe
```

**Expected output** (when prerequisites are met):

```text
Value: -42
Invalid number
```


### Asynchronous native compute tasks

Spawn two scalar-only task functions on separate native threads, then join with await. Work is concurrent and task functions cannot perform I/O or access managed objects.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/tasks.aev`

```aevrix
task total(n: u64) -> u64 {
    var result = 0
    for i in range(n) {
        result += i
    }
    return result
}

let a = spawn(total, 1000000)
let b = spawn(total, 2000000)

print(await(a), await(b))
```

**macOS / Linux**

```sh
aevc check examples/tutorials/tasks.aev
aevc build examples/tutorials/tasks.aev -o build/tasks --release
./build/tasks
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/tasks.aev
aevc build examples/tutorials/tasks.aev -o build/tasks.exe --release
.\build\tasks.exe
```

**Expected output** (when prerequisites are met):

```text
499999500000 1999999000000
```


### Command-line arguments

argc() includes the executable; arg(1) and arg(2) are the arguments. Inputs must be unsigned integers. An invalid numeric string terminates with a diagnostic.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/arguments.aev`

```aevrix
fn main() -> u64 {
    if (argc() != 3) {
        print("Usage: add NUMBER NUMBER");
        return 2;
    }
    let left = parse_u64(arg(1));
    let right = parse_u64(arg(2));
    print(left + right);
    return 0;
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/arguments.aev
aevc build examples/tutorials/arguments.aev -o build/add --release
./build/add 19 23
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/arguments.aev
aevc build examples/tutorials/arguments.aev -o build/add.exe --release
.\build\add.exe 19 23
```

**Expected output** (when prerequisites are met):

```text
42
```


### Multi-file modules

The import loads a sibling declaration-only module. Top-level statements run in the entry file; save both files in their indicated directories.

**Runnable locally with listed prerequisites.**

File: `examples/project/main.aev`

```aevrix
import "lib/math.aev"

print(triangular(10))
print(square(12))
```

File: `examples/project/lib/math.aev`

```aevrix
fn triangular(n: u64) -> u64 { return n * (n + 1) / 2; }
fn square(n: u64) -> u64 { return n * n; }
```

**macOS / Linux**

```sh
aevc check examples/project/main.aev
aevc build examples/project/main.aev -o build/project --release
./build/project
```

**Windows PowerShell**

```powershell
aevc check examples/project/main.aev
aevc build examples/project/main.aev -o build/project.exe --release
.\build\project.exe
```

**Expected output** (when prerequisites are met):

```text
55
144
```

