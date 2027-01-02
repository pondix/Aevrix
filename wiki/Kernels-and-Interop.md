# Data-parallel kernels and native C interop

Kernel files describe typed array maps and reductions. The compiler emits a validated public C ABI wrapper, and general programs can attach kernel files using `--kernels`. Choose C or direct LLVM; strict math preserves the documented accumulation semantics.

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

---

[Home](Home) · [Examples](Examples-Index) · [LLVM backend](Performance-Backend) · [Benchmark evidence](Performance-Evidence) · [Distributed compute](Distributed-Compute) · [Canonical repository reference](https://github.com/pondix/Aevrix/blob/main/docs/LANGUAGE-REFERENCE.md)
