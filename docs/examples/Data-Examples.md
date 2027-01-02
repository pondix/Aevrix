# Arrays, numeric processing and files

[Back to examples](../EXAMPLES.md)

Run commands from the extracted Aevrix source repository root. Bootstrap once with `sh install.sh` (macOS/Linux) or `.\install.cmd` (Windows PowerShell, with a matching C/C++ toolchain installed). On macOS/Linux: `export PATH="$PWD/bin:$PATH"`; on Windows PowerShell: `$env:Path = "$PWD\bin;$env:Path"`. Make the output directory using `mkdir -p build` or `New-Item -ItemType Directory -Force build`. Windows x86-64 and ARM64 are native CI targets; see the qualification report for commit-specific results. Use the actual installed toolchain and optional client libraries from the platform guide. All examples compile without Python; the optional database bridge and development CGI adapter require Python.

### Array indexing and sorting

Create an array literal, sort in place, read through checked indexing, and iterate directly over values.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/arrays.aev`

```aevrix
let values = [9, 2, 7, 4]
sort(values)
print(values[0])
print(values[3])

var total = 0
for value in values {
    total += value
}
print(total)
```

**macOS / Linux**

```sh
aevc check examples/tutorials/arrays.aev
aevc build examples/tutorials/arrays.aev -o build/arrays --release
./build/arrays
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/arrays.aev
aevc build examples/tutorials/arrays.aev -o build/arrays.exe --release
.\build\arrays.exe
```

**Expected output** (when prerequisites are met):

```text
2
9
22
```


### Typed dictionaries

A dynamically sized, string-keyed u64 dictionary. Use bracket access, compound assignment, len and a default for missing keys.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/dictionaries.aev`

```aevrix
let stock = dict_u64()
stock["apples"] = 10
stock["oranges"] = 5
stock["apples"] += 2

print("Apples:", stock["apples"])
print("Kinds:", len(stock))
print("Pears:", get(stock, "pears", 0))
```

**macOS / Linux**

```sh
aevc check examples/tutorials/dictionaries.aev
aevc build examples/tutorials/dictionaries.aev -o build/dictionaries --release
./build/dictionaries
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/dictionaries.aev
aevc build examples/tutorials/dictionaries.aev -o build/dictionaries.exe --release
.\build\dictionaries.exe
```

**Expected output** (when prerequisites are met):

```text
Apples: 12
Kinds: 2
Pears: 0
```


### Vector mathematics

Compute the Euclidean norm of a vector and a power using f64 arithmetic.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/numerical.aev`

```aevrix
let a = array_f64(3)
a[0] = 3.0
a[1] = 4.0
a[2] = 12.0
print(math_sqrt(dot_f64(a, a)))
print(math_pow(2.0, 3.0))
```

**macOS / Linux**

```sh
aevc check examples/tutorials/numerical.aev
aevc build examples/tutorials/numerical.aev -o build/numbers --release
./build/numbers
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/numerical.aev
aevc build examples/tutorials/numerical.aev -o build/numbers.exe --release
.\build\numbers.exe
```

**Expected output** (when prerequisites are met):

```text
13
8
```


### Parse structured JSON

Validate JSON, extract a string and convert an array to typed floating-point values.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/json.aev`

```aevrix
let input = "{\"name\":\"Aevrix\",\"values\":[2,3,4]}"
if (json_valid(input)) {
    print(json_string(json_get(input, "name")))
    let numbers = json_f64_array(json_get(input, "values"))
    print(sum_f64(numbers))
}
```

**macOS / Linux**

```sh
aevc check examples/tutorials/json.aev
aevc build examples/tutorials/json.aev -o build/json --release
./build/json
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/json.aev
aevc build examples/tutorials/json.aev -o build/json.exe --release
.\build\json.exe
```

**Expected output** (when prerequisites are met):

```text
Aevrix
9
```


### File input and output

Writes then appends to the specified disposable file. The file is overwritten; use the build directory, not an existing data file.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/files.aev`

```aevrix
let path = arg(1)
write_file(path, "Aevrix")
file_append(path, " rocks!")
print(read_file(path))
print(file_size(path))
```

**macOS / Linux**

```sh
aevc check examples/tutorials/files.aev
aevc build examples/tutorials/files.aev -o build/files --release
./build/files build/example-note.txt
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/files.aev
aevc build examples/tutorials/files.aev -o build/files.exe --release
.\build\files.exe build/example-note.txt
```

**Expected output** (when prerequisites are met):

```text
Aevrix rocks!
13
```


### Map across arrays with fused kernels

Attach the kernel module using --kernels. The map performs XOR and multiplication on each pair of elements. Both source files are required.

**Runnable locally with listed prerequisites.**

File: `examples/array_pipeline.aev`

```aevrix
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
```

File: `examples/maps.aev`

```aevrix
kernel affine(x: f64[], scale: f64, shift: f64) -> f64[] {
    return x * scale + shift;
}
kernel mix(x: u64[], y: u64[]) -> u64[] {
    return (x ^ y) * 3;
}
```

**macOS / Linux**

```sh
aevc check examples/array_pipeline.aev --kernels examples/maps.aev
aevc build examples/array_pipeline.aev --kernels examples/maps.aev -o build/pipeline --release
./build/pipeline
```

**Windows PowerShell**

```powershell
aevc check examples/array_pipeline.aev --kernels examples/maps.aev
aevc build examples/array_pipeline.aev --kernels examples/maps.aev -o build/pipeline.exe --release
.\build\pipeline.exe
```

**Expected output** (when prerequisites are met):

```text
21
12
```


### Compose reusable maps into one traversal

Attach the kernel module. Earlier map declarations are inlined into the final map or reduction, avoiding intermediate arrays; proven length-based indices stay in range. Both source files are required.

**Runnable locally with listed prerequisites.**

File: `examples/composed_pipeline.aev`

```aevrix
let prices = [10, 20, 30, 40]
let quantities = [2, 1, 3, 5]
let regions = [1, 2, 1, 2]
print(region_revenue(prices, quantities, regions, 1))
let values = region_values(prices, quantities, regions, 2)
for i in 0..len(values) {
    print(values[i])
}
```

File: `examples/composed_kernels.aev`

```aevrix
// Each prior map is an element expression; composing it does not allocate.
kernel revenue(price: u64[], quantity: u64[]) -> u64[] {
    return price * quantity;
}
kernel mask_region(value: u64[], region: u64[], wanted: u64) -> u64[] {
    return select(region == wanted, value, 0);
}
kernel region_revenue(price: u64[], quantity: u64[], region: u64[], wanted: u64) -> u64 {
    return sum(mask_region(revenue(price, quantity), region, wanted));
}
kernel region_values(price: u64[], quantity: u64[], region: u64[], wanted: u64) -> u64[] {
    return mask_region(revenue(price, quantity), region, wanted);
}
```

**macOS / Linux**

```sh
aevc check examples/composed_pipeline.aev --kernels examples/composed_kernels.aev
aevc build examples/composed_pipeline.aev --kernels examples/composed_kernels.aev -o build/composed --release
./build/composed
```

**Windows PowerShell**

```powershell
aevc check examples/composed_pipeline.aev --kernels examples/composed_kernels.aev
aevc build examples/composed_pipeline.aev --kernels examples/composed_kernels.aev -o build/composed.exe --release
.\build\composed.exe
```

**Expected output** (when prerequisites are met):

```text
110
0
20
0
200
```


### Reduction and native kernel interop

Call the moments kernel from a general program. For [1,2,3,4], sum + sum of squares is 40. Both source files are required.

**Runnable locally with listed prerequisites.**

File: `examples/hybrid.aev`

```aevrix
fn main() -> void {
    let data = array_u64(4);
    set_u64(data, 0, 1);
    set_u64(data, 1, 2);
    set_u64(data, 2, 3);
    set_u64(data, 3, 4);
    print_u64(moments(data));
}
```

File: `examples/analytics.aev`

```aevrix
// A masked SQL-style aggregate, computed in one pass.
kernel filtered_revenue(price: u64[], quantity: u64[], region: u64[], wanted: u64) -> u64 {
    let revenue = price * quantity;
    let match = region == wanted;
    return sum(select(match, revenue, 0));
}

// Multiple reductions automatically share one traversal.
kernel moments(data: u64[]) -> u64 {
    return sum(data) + sum(data * data);
}

kernel count_large(data: u64[], threshold: u64) -> u64 {
    return count(data > threshold);
}

kernel dot(left: f64[], right: f64[]) -> f64 {
    return sum(left * right);
}

// Integer mixing: a general compute workload, not database-specific.
kernel mix_hash(data: u64[]) -> u64 {
    let a = data ^ (data >> 33);
    let b = a * 18397679294719823053;
    let c = b ^ (b >> 33);
    let d = c * 14181476777654086739;
    return sum(d ^ (d >> 33));
}
```

**macOS / Linux**

```sh
aevc check examples/hybrid.aev --kernels examples/analytics.aev
aevc build examples/hybrid.aev --kernels examples/analytics.aev -o build/aggregate --release
./build/aggregate
```

**Windows PowerShell**

```powershell
aevc check examples/hybrid.aev --kernels examples/analytics.aev
aevc build examples/hybrid.aev --kernels examples/analytics.aev -o build/aggregate.exe --release
.\build\aggregate.exe
```

**Expected output** (when prerequisites are met):

```text
40
```

