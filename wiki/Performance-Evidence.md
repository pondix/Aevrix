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

The Linux job also verified 192 manifest files and six C-comparison workloads. The tutorial suite compiles 34 examples, executes 22 local examples, and compile-checks 12 examples requiring external services. The live integration jobs exercise separately configured connector and model fixtures. The exact artifacts and logs in the linked workflow are authoritative. Documentation-only commits still receive their own qualification run; previous receipts must not be relabeled as the new source's receipts.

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
```

Keep the preserved compiler until finished comparing; on Windows use a corresponding `.exe` path. Run regular qualification with `--portable-benchmark` to match the ARM64 workflow configuration. Repeat performance tests on a quiet machine with the same power/thermal configuration. Review `build/qualification-benchmarks.json`, including paired sample distributions and correctness outcomes. Do not compare measurements across different CPUs, input sizes, compiler flags, or worker policies as if they were paired.

---

[Home](Home) · [Examples](Examples-Index) · [LLVM backend](Performance-Backend) · [Release qualification](Release-Qualification)
