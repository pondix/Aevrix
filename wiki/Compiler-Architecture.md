# Compiler and runtime architecture

## Compilation pipeline

```mermaid
flowchart TD
  A[Source files and local modules] --> B[Native C++17 lexer and parser]
  B --> C[Typed AST and static checks]
  C --> D[C11 lowering for general programs]
  C --> E[Kernel fusion and scheduling]
  E --> F[C11 kernel lowering]
  E --> G[Direct LLVM kernel IR and object emission]
  D --> H[Native toolchain and link]
  F --> H
  G --> H
  R[Embedded checked C runtime] --> H
  H --> I[Executable or native shared library]
```

The actual native compiler is implemented in `native/`. The Python implementation in `aevrix/` is the earlier reference frontend; it is not the native compiler's execution path.

## Components and maintenance boundaries

| Component | Responsibility |
| --- | --- |
| [`native/main.cpp`](https://github.com/pondix/Aevrix/blob/main/native/main.cpp) | Entry point, flags, compiler orchestration |
| [`native/general.hpp`](https://github.com/pondix/Aevrix/blob/main/native/general.hpp) | General-language checking and C lowering |
| [`native/kernel.hpp`](https://github.com/pondix/Aevrix/blob/main/native/kernel.hpp) | Kernel lowering, checked ABI wrappers and worker dispatch |
| [`native/llvm_ir.hpp`](https://github.com/pondix/Aevrix/blob/main/native/llvm_ir.hpp) | Typed kernel IR emission |
| [`native/worker_pool.hpp`](https://github.com/pondix/Aevrix/blob/main/native/worker_pool.hpp) | Platform worker dispatch and lifetime controls |
| [`runtime/`](https://github.com/pondix/Aevrix/tree/main/runtime) | Managed values, standard library, database, HTTP, JSON and task APIs |
| [`native/embedded_runtime.hpp`](https://github.com/pondix/Aevrix/blob/main/native/embedded_runtime.hpp) | Embedded runtime source used during native compilation |
| [`tests/`](https://github.com/pondix/Aevrix/tree/main/tests) | Regression tests and evidence |
| [`bench/`](https://github.com/pondix/Aevrix/tree/main/bench) | Independently checked performance harnesses |

## Application boundary

The generated executable contains only the required native runtime modules and depends on a compatible target toolchain/runtime. Optional database/HTTP operations load matching native client libraries or use the explicitly configured bridge. Managed values have deterministic cleanup; task functions do not access the shared managed allocator. Kernels receive checked buffers, use synchronous lifetime guarantees, and can schedule disjoint map chunks. Foreign native code is a trusted boundary.

Explore [runtime semantics](Runtime-and-Safety), [native kernels](Kernels-and-Interop) and [direct LLVM](Performance-Backend) for the corresponding contracts.

---

[Home](Home) · [Examples](Examples-Index) · [Compiler CLI](Compiler-CLI) · [Contributing](Contributing)
