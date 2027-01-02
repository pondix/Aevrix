# Native qualification and measured performance

This record identifies tested commits, not the current branch by assumption. A passing correctness suite does not establish that Aevrix is faster than every C implementation.

## Cross-platform qualification

[Workflow run #18](https://github.com/pondix/Aevrix/actions/runs/53263002033) passed all eleven executed jobs on commit [378c86c](https://github.com/pondix/Aevrix/commit/378c86c65ec99c7638bb00a25df32c2b43039bb7), on 2 January 2027. The release promotion job was skipped.

| Job | Result |
| --- | --- |
| Linux x86-64 | Pass; 223 regression tests, 0 skipped; ASan/UBSan and LeakSanitizer |
| Linux ARM64 | Pass |
| macOS Intel | Pass |
| macOS Apple Silicon | Pass; matched prior-compiler LLVM benchmark |
| Windows x86-64 | Pass (native; sanitizer checks explicitly omitted) |
| Windows ARM64 | Pass (native; sanitizer checks explicitly omitted) |
| Live native connectors | Pass |
| Live SQL Server / ODBC | Pass |
| Live Oracle | Pass |
| Live additional connectors | Pass |
| Docker / live AI | Pass |

The Linux job also verified 192 manifest files and six C-comparison workloads. That run compiled 34 examples, executed 22 locally, and compile-checked 12 requiring external services. The live integration jobs exercise separately configured connector and model fixtures. The exact artifacts and logs in the linked workflow are authoritative. Documentation-only commits still receive their own qualification run; previous receipts must not be relabeled as the new source's receipts.

## Apple Silicon: current matched kernel comparison

[macOS ARM64 job #18](https://github.com/pondix/Aevrix/actions/runs/53263002033/job/164946052787): candidate `378c86c`, baseline `83dccf7`, portable LLVM, 2 million rows, 21 randomized timing rounds, up to 4 workers. Both Aevrix versions and the C baseline receive the same input; compare the fastest valid implementation. The time values below are medians, in milliseconds. Speedup is the median of same-round ratios, so it can differ from the ratio of medians. Q1–Q3 is the middle half of observed ratios, not a confidence interval. Greater than 1 favors the candidate.

| Workload | Aevrix ms | C ms | Paired speedup vs C (Q1–Q3) | Paired speedup vs previous (Q1–Q3) |
| --- | ---: | ---: | ---: | ---: |
| Filtered revenue | 1.668333 | 1.548083 | 1.011 (0.922–1.049) | 1.099 (0.974–1.307) |
| Moments | 0.493958 | 0.483209 | 1.049 (0.864–1.197) | 0.979 (0.815–1.052) |
| Integer mixing | 1.058042 | 0.955791 | 0.927 (0.843–1.119) | 1.002 (0.894–1.060) |
| Strict dot product | 2.080459 | 2.081667 | 0.997 (0.979–1.014) | 1.002 (0.983–1.019) |
| Relaxed dot product | 0.752792 | 0.735833 | 0.985 (0.944–1.043) | 0.972 (0.920–1.004) |
| Fused array map | 1.265500 | 1.258750 | 1.004 (0.882–1.135) | 0.959 (0.910–1.058) |

All six workloads passed output verification. Results are mixed: several are near parity, and integer mixing is slower than C in this measurement. Strict dot retains ordered accumulation; relaxed dot has a different math contract. Do not compare the two as equivalent implementations.

## Managed memory and adaptive worker improvements

[macOS ARM64 job #17](https://github.com/pondix/Aevrix/actions/runs/53262421504/job/164944255319): candidate `83dccf7`, baseline `88c1cd5`. The managed-allocation benchmark uses 8,192 elements, 5,000 repetitions and 11 rounds, excluding setup. The compiler avoids redundant zeroing for fresh, fully overwritten managed buffers. The benchmark validates all values and independent checksums.

| Workload | Before ms | After ms | Ratio of medians |
| --- | ---: | ---: | ---: |
| Array clone | 11.118 | 6.351 | 1.751× |
| Managed kernel map | 18.361 | 14.008 | 1.311× |

These are **previous-Aevrix comparisons**, not speedups versus C. In the separate 400,000-row, eight-worker-cap test, integer mixing improved 1.184× (21 paired rounds; Q1–Q3 1.050–1.353). In the 2-million-row default four-worker comparison, moments improved 1.150× (Q1–Q3 1.044–1.204), while integer mixing measured 0.933× (0.742–1.406). The follow-up retained the fixed path for standard four-worker builds. Do not multiply the ratios from different runs: runner load and baseline measurements differ.

## Composable kernel and runtime revision: local Linux x86-64 evidence

These measurements use the **same Linux x86-64 host**, not Apple Silicon. The preserved baseline native compiler is from source commit [d4f2121](https://github.com/pondix/Aevrix/commit/d4f212177dffb299b9544be3f18399bdc5e018cc), binary SHA-256 `ac74bf282e23dd339e1d244e02c06634e959ec887a5be92bac3127028a8783a2`. The optimized native compiler SHA-256 is `68930342b0e826bf5658206198a9d23b7e6a5097b8d6566d5a114717c1850850`. The qualification core/documentation digest before this results-only documentation update was `954051c1f1aef29b73db067d039a66d1eeaa8ef51a66c86c1ffc9f0f6dc1b625`.

### Composed data pipeline (500,000 rows, 12 iterations, 11 randomized rounds, LLVM, four-worker cap)

| Path | Median elapsed ms | Peak managed bytes |
| --- | ---: | ---: |
| Previous compiler, materialized stages | 50.322329 | 20,000,400 |
| Optimized compiler, materialized stages | 45.376638 | 20,000,400 |
| Optimized compiler, composed reduction | 2.561222 | 12,000,240 |

The paired median improvement over the **current materialized** path was 16.609× (Q1–Q3 14.866–19.318), with 40% less managed peak memory. Paired improvement over the preceding compiler's materialized path was 18.423×. All timed checksums matched the independently computed result. This comparison measures a new composition technique against materializing intermediates, not against hand-fused C, and is not a universal language speedup.

[Raw composition measurements](https://github.com/pondix/Aevrix/blob/main/bench/composition-linux-x86_64.json).

### General application and build comparisons (11 rounds, ratio of medians)

| Workload | Before ms | After ms | Speedup |
| --- | ---: | ---: | ---: |
| Unsigned arithmetic | 2.859423 | 3.011654 | 0.949× |
| Function calls | 1.768393 | 1.858329 | 0.952× |
| Bit operations | 2.242911 | 2.361229 | 0.950× |
| Owned return | 14.676237 | 16.690782 | 0.879× |
| Owned record | 120.817357 | 126.765505 | 0.953× |
| Indexed array scan | 0.228075 | 0.250638 | 0.910× |
| Repeated text | 5.501086 | 2.309461 | 2.382× |
| Unsigned sorting | 46.654869 | 17.226216 | 2.708× |
| Hello build | 207.699888 | 230.155550 | 0.902× |
| Numeric build | 558.843425 | 595.655529 | 0.938× |

Sorting used 700,000 unsigned values, other application cases used one million iterations or elements. The strongest improvements are in sorting and repeated text; several small arithmetic, ownership, indexing and build cases measured lower. Do not claim universal acceleration or a consistent improvement from bounds-check elimination based on these timings. [Raw application timings](https://github.com/pondix/Aevrix/blob/main/bench/optimizations-linux-x86_64.json).

The six portable direct-LLVM C comparisons completed with verified outputs in 21 rounds. See [raw kernel timings](https://github.com/pondix/Aevrix/blob/main/bench/optimization-kernels-linux-x86_64.json) for variant-level samples and spreads. Local validation ran 228 tests with no skipped cases; documentation, ASan/UBSan and six C-comparison workloads passed. Required LeakSanitizer could not run in this traced execution environment (its probe explicitly reported ptrace incompatibility), so the strict local qualification status was **failed**, not an official release receipt. The source and native-target CI must be qualified independently; documentation-only evidence updates change the overall source digest.

## Byte-local runtime optimization: Linux x86-64

The baseline is the native compiler from [c1b2839](https://github.com/pondix/Aevrix/commit/c1b2839e3dc60d0f2894187d72c55ae5d2910d33). Candidate and baseline were built on the same host, with identical release flags; compilation and input construction are outside timed runtime intervals. Each result uses 21 randomized paired rounds. These are previous-Aevrix comparisons, not C comparisons.

| Workload | Before ms | After ms | Paired speedup (Q1–Q3) |
| --- | ---: | ---: | ---: |
| u64 sort | 22.801 | 22.465 | 0.996× (0.934–1.063) |
| u64 sort byte | 10.571 | 1.728 | 6.106× (5.521–7.184) |
| single byte repeat | 1.727 | 1.496 | 1.135× (1.013–1.285) |
| single byte replace | 110.635 | 5.696 | 18.021× (15.646–24.334) |

The sort tests use one million keys; the byte-specific workload has only one varying byte. Repetition and replacement use five million repetitions (replacement input is ten million bytes). Full-range sort is effectively unchanged in this run. Q1–Q3 is dispersion, not confidence. [Raw runtime measurements](https://github.com/pondix/Aevrix/blob/main/bench/byte-optimizations-linux-x86_64.json).

The same candidate passed 228 regression tests, documentation, ASan/UBSan and six aligned C comparisons. LeakSanitizer was unavailable in the traced environment; local qualification was partial. Tested source digest before this evidence-only documentation update: `fd2c674fa64aceddcaccaaff4174e8434c4cbf6c6a9470935b3485e870827564`. [Raw aligned kernel comparisons](https://github.com/pondix/Aevrix/blob/main/bench/aligned-kernels-linux-x86_64.json). Subsequent native CI for compiler commit 2585a59 completed; formal production promotion remains required.

## Native CI on the byte-local compiler revision

[Run 53346818225](https://github.com/pondix/Aevrix/actions/runs/53346818225) completed successfully for [2585a59](https://github.com/pondix/Aevrix/commit/2585a599d2ccfb7fa9dc80bd01ce408692ef9030). All eleven executed jobs passed, including Linux x86-64 with required LeakSanitizer and the Apple Silicon macOS ARM64 job (228 regression tests, no skips, ASan/UBSan and six C comparisons). Apple LeakSanitizer reported unsupported_toolchain; Linux reported passed. The promotion job was skipped. The updated database tutorial examples are a documentation/example revision; no compiler or runtime files change. This evidence is not a new Apple M3 benchmark result or a GA promotion.

## Reproduce on your machine

From the existing source checkout, preserve its working, trusted host compiler *before* updating. Then rebuild the updated source:

```sh
OLD=$(mktemp -d)
cp bin/aevc "$OLD/aevc-before"
# Update source with Git, then:
sh install.sh
python3 qualify.py --before-compiler "$OLD/aevc-before" --benchmark-rounds 21
python3 bench/run.py --backend llvm --portable --rows 400000 --workers 8 \
  --rounds 21 --before-compiler "$OLD/aevc-before" --before-backend llvm --json build/paired-workers.json
python3 bench/compare_allocations.py --before "$OLD/aevc-before" --after bin/aevc \
  --rows 8192 --iterations 5000 --rounds 11 --json build/paired-allocations.json
python3 bench/compare_fusion.py --before "$OLD/aevc-before" --after bin/aevc \
  --json build/paired-composition.json
python3 bench/compare_upgrade.py --before "$OLD/aevc-before" --after bin/aevc \
  --iterations 1000000 --sort-rows 700000 --rounds 11 --json build/paired-optimizations.json
```

Keep the preserved compiler until finished comparing; on Windows use a corresponding `.exe` path. Run regular qualification with `--portable-benchmark` to match the ARM64 workflow configuration. Repeat performance tests on a quiet machine with the same power/thermal configuration. Review `build/qualification-benchmarks.json`, including paired sample distributions and correctness outcomes. Do not compare measurements across different CPUs, input sizes, compiler flags, or worker policies as if they were paired.

---

[Home](Home) · [Examples](Examples-Index) · [LLVM backend](Performance-Backend) · [Release qualification](Release-Qualification)
