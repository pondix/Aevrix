# Distributed compute

Run independent typed integer array computations on several servers using native Aevrix workers. The coordinator streams binary array chunks from files, dispatches concurrently over authenticated SSH, and merges results in input order. No Python runtime, message broker, remote compiler service or public listening port is needed.

## Local multi-worker example

From the compiler source root after installation:

```sh
mkdir -p build
./aevc cluster build examples/distributed.aev --kernel revenue -o build/revenue-worker --backend llvm --threads 4
printf '10 20 30 40 50 60\n' > build/prices.txt
printf '1 2 3 4 5 6\n' > build/quantities.txt
./aevc cluster pack build/prices.txt -o build/prices.bin
./aevc cluster pack build/quantities.txt -o build/quantities.bin
./aevc cluster run examples/distributed.aev --kernel revenue --worker build/revenue-worker --node local --node local --node local --input build/prices.bin --input build/quantities.bin
```

Expected output: `910`. Each local node is a separate native process. The source is:

```aevrix
kernel revenue(price: u64[], quantity: u64[]) -> u64 {
    return sum(price * quantity);
}
```

Windows: use `aevc.cmd`, `build/revenue-worker.exe` and PowerShell `Set-Content` for text files. Set `--backend c` if LLVM is unavailable.

## Several servers

1. Configure OpenSSH key authentication, independently verify each host key and populate your local known_hosts. Define aliases such as `compute-a`, `compute-b`, `compute-c` in your SSH configuration. Test `ssh -o BatchMode=yes -o StrictHostKeyChecking=yes compute-a true`.
2. On each server install the matching native Aevrix compiler, use the same kernel source, and build the worker on that server (ARM64 and x86_64 need separate executable builds). Use a dedicated least-privilege SSH account. Install the executable at the same absolute path on every POSIX server (for example `/home/compute/revenue-worker`).
3. From the coordinator:

```sh
./aevc cluster run examples/distributed.aev --kernel revenue \
  --worker /home/compute/revenue-worker \
  --node compute-a --node compute-b --node compute-c \
  --input build/prices.bin --input build/quantities.bin
```

SSH uses batch mode, strict host key verification, connection and liveness settings, plus a bounded per-worker execution timeout. Workers accept one framed binary request on stdin and return one response on stdout; use a clean SSH command environment. The kernel signature rejects accidentally mismatched binaries, not malicious servers. Trust your worker hosts and account configuration; do not put public credentials into source or deploy a general remote execution listener.

## Map and count jobs

```aevrix
kernel scale(data: u64[], factor: u64) -> u64[] {
    return data * factor;
}
kernel above_limit(data: u64[], limit: u64) -> u64 {
    return count(data > limit);
}
```

```sh
./aevc cluster build examples/distributed.aev --kernel scale -o build/scale-worker --backend llvm
./aevc cluster run examples/distributed.aev --kernel scale --worker build/scale-worker --node local --node local --input build/prices.bin --scalar 3 --output build/scaled.bin
./aevc cluster unpack build/scaled.bin
```

Expected output: 30, 60, 90, 120, 150, 180 (one per line). The output map is published atomically only after all worker responses are accepted. Scalar results are printed after all chunks complete; unsigned partials combine modulo 2^64. Invalid length, failed worker, timeout, malformed response or wrong kernel signature aborts the job.

## Options and limits

- Each `--input` contains raw little-endian unsigned 64-bit words. Provide one file per array parameter in declaration order. Files must be regular files of equal length. Each `--scalar` is an unsigned decimal integer in scalar declaration order.
- Repeat `--node` for up to 64 concurrent workers; repeat local for separate local processes. Use `--ssh-config FILE` for a dedicated OpenSSH client configuration. Remote aliases must be preconfigured; worker paths are restricted to safe absolute POSIX paths.
- `--chunk-rows N` defaults to 1,048,576, capped by the 128 MiB array-word budget per job. The coordinator dispatches waves of concurrent shards and writes maps in chunk order.
- `--timeout SECONDS` defaults to 120; allowed range 1–3600. A failed job aborts rather than publishing partial results. Restart the job to retry. Remote SSH disconnection cannot guarantee immediate termination on a failed server.
- Distributable kernels accept u64 and u64[] arguments, up to 16 total. They return u64[] element-wise maps, or a single top-level u64 sum/count. Arbitrary scalar post-reduction expressions, strict floating point, shared mutable state, general functions, dynamic work stealing and distributed transactions are not implemented. Integer modulo arithmetic makes merging associative.
- Input and output are file-based, not an in-memory cluster API. Cluster scaling depends on compute intensity, disk/network throughput and server capacity. Small or memory-bound jobs often run faster locally. Real multi-host scaling requires a benchmark on your actual network.

The same implementation can use Linux, macOS or Windows coordinators with suitable native compiler and OpenSSH clients. Remote command examples target POSIX worker hosts. Local multi-process execution has automated correctness coverage; physical multi-host and native non-Linux qualification require their own runs.

---

[Home](Home) · [Examples](Examples-Index) · [Kernels and interop](Kernels-and-Interop) · [Runtime and safety](Runtime-and-Safety)
