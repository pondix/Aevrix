# Language basics and CLI

[Back to examples](../EXAMPLES.md)

Run commands from the extracted Aevrix source repository root. Bootstrap once with `sh install.sh` (macOS/Linux) or `.\install.cmd` (Windows PowerShell, with a matching C/C++ toolchain installed). On macOS/Linux: `export PATH="$PWD/bin:$PATH"`; on Windows PowerShell: `$env:Path = "$PWD\bin;$env:Path"`. Make the output directory using `mkdir -p build` or `New-Item -ItemType Directory -Force build`. Windows support remains pending native qualification. Use the actual installed toolchain and optional client libraries from the platform guide. All examples compile without Python; the optional database bridge and development CGI adapter require Python.

### Hello world

A complete program with an entry point and standard output.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/hello.aev`

```aevrix
fn main() -> void {
    print("Hello, Aevrix!");
}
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
    if (n < 2) { return 1; }
    return n * factorial(n - 1);
}

fn main() -> void {
    print(factorial(5));
    var total: u64 = 0;
    for (i in range(1, 6)) {
        total = total + i;
    }
    print(total);
}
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

The import loads a sibling module, relative to the importing source. Save both files in their indicated directories.

**Runnable locally with listed prerequisites.**

File: `examples/project/main.aev`

```aevrix
import "lib/math.aev";
fn main() -> void {
    print(triangular(10));
    print(square(12));
}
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

