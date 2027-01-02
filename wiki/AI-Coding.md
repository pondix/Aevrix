# AI coding and optimization

The native compiler is also a coding assistant. It connects to a model you choose; no Python, editor plugin or paid account is required for local coding assistance. The model service and model weights are separate.

## 1. Connect a model

Run Ollama locally. Select an installed code-capable model from `ollama list` (or install one using `ollama pull MODEL`). From the compiler repository root on macOS/Linux:

```sh
export AEVRIX_AI_MODEL='YOUR_INSTALLED_MODEL'
./aevc ai --help
```

On Windows PowerShell use `$env:AEVRIX_AI_MODEL = 'YOUR_INSTALLED_MODEL'` and replace `./aevc` with `.\aevc.cmd`. You can also use `aevc` from PATH, including inside the supplied Docker developer image.

## 2. Autocode and repair compiler errors

```sh
./aevc ai code "Create a CLI that sums unsigned integers from command-line arguments" -o sum.aev
./aevc check sum.aev
```

The assistant sends the task, actual Aevrix syntax and builtin signatures to the model. The first reply is checked with the native compiler frontend. If it has a syntax, import or type error, the assistant sends back the previous reply and compiler diagnostic, asking for a corrected complete file. It stops on the first successful compiler check or after three total model requests by default.

Use `--attempts 1` for one model request or `--attempts 5` for up to five. `generate` remains an alias for `code`. If all attempts fail, the command returns exit status 2 and never creates an output file. Without `-o`, successful source goes to stdout; the last usable failed draft may also go to stdout on failure (check the exit status). Progress and compiler errors go to stderr. HTTP/provider failures stop immediately.

Existing files cannot be overwritten. Use a new destination; review before executing or replacing your own source.

## 3. Autocode with a reviewer

Generate a draft, check it, ask a reviewer for concrete improvements, apply useful feedback and check the revised source — in one command:

```sh
./aevc ai develop "Write a CLI that accepts two unsigned integers and prints their sum" -o add.aev
./aevc ai evolve add.aev -o add-improved.aev --focus "Improve input validation and minimize allocations"
```

Each command creates a new `.aev` file and an adjacent `.review.md` report. The initial writer uses the configured model. By default, the reviewer uses that same model in a separate request; set `--review-model MODEL` to choose another installed model at the same provider/endpoint. The assistant checks the initial draft and every replacement with the real compiler frontend.

```sh
./aevc ai evolve examples/tutorials/arguments.aev -o add-improved.aev \
  --review-model YOUR_REVIEW_MODEL --review-rounds 3 --attempts 3
```

- `--review-rounds 1..3` bounds review calls (default 2). A rewrite is attempted only when the reviewer asks for a change and another review remains. Three reviews permit up to two reviewed rewrites.
- `--attempts 1..5` bounds writer calls per draft (default 3). The maximum is 18 model requests with three reviews and five writer attempts.
- `--report FILE.md` selects a new report path instead of the default `output.review.md`.
- Reports distinguish an advisory reviewer verdict, unresolved findings at the review limit, malformed review responses, identical rewrites and rejected rewrites. If a replacement cannot pass the compiler check, the last checked draft is retained. The command succeeds when a checked draft and its report were saved; that does not mean all reviewer findings were resolved.
- If the first draft cannot pass, nothing is saved and exit status 2 is returned. Transport/provider failures may stop the workflow before files are saved. Existing output and report files are never overwritten.
- The model receives only task, source, explicitly selected context/evidence, compiler diagnostics and preceding review feedback. It cannot invoke shell commands or run generated code. Model assessments are advisory; compiler checks are not proof of correct behavior.

Both commands support the same explicit `--context`, `--focus` and `--benchmark` options. All generated code and report content must be reviewed before use.

## 4. Compare the original with an improved program

After reviewing both source files, compare actual executable outputs and timings using identical release build settings:

```sh
mkdir -p build
./aevc ai evolve examples/tutorials/arguments.aev -o add-improved.aev --focus "Preserve exact CLI output and exit statuses"
# Review add-improved.aev and add-improved.review.md before continuing.
python3 bench/compare_programs.py examples/tutorials/arguments.aev add-improved.aev \
  --trust-code --cases examples/tutorials/arguments-cases.json --rounds 11 --json build/add-comparison.json
./aevc ai suggest add-improved.aev --benchmark build/add-comparison.json
```

The optional comparison script compiles both general-purpose programs once with `--release`, warms each once per test case, then alternates them in randomized paired order. It checks every execution against the original's output bytes, stderr and exit code, and refuses to publish timing results on any mismatch. Reports contain individual wall-clock samples, median times and the original/candidate speed ratio. Process startup is included, so use representative compute-heavy inputs for meaningful performance measurements. This is not a kernel-only microbenchmark or a proof that the programs are equivalent for every input.

The required `--trust-code` switch explicitly authorizes running both programs. **This is not a sandbox:** do not use it on unreviewed code or programs that perform unsafe I/O, create background processes, or depend on mutable external state. Execution occurs in separate temporary working directories with your normal OS privileges and environment. Only deterministic command-line programs are suitable. The direct child has a time limit and the harness reads up to 1 MiB per output stream; the files themselves can grow during execution. The benchmark report does not include raw program arguments, input or output, but does contain test names, hashes and timings. Be careful before sharing even these details.

Test cases are a JSON array with optional `name`, `args` (strings), `stdin` (UTF-8), `exit` (default 0), `stdout` and `stderr` (optional exact expected UTF-8 bytes, including actual newline bytes; Aevrix print emits LF on Windows as well as POSIX). Omit the expected streams to compare the outputs against the original only. Without `--cases`, run one case with no arguments, empty stdin and expected exit 0. Use 3–101 rounds and a 1–120 second per-execution timeout. The `--json` output must be a new file.

## 5. Get specific recommendations and improved code

```sh
./aevc ai suggest examples/stdlib.aev --focus "Find unnecessary allocations and slow operations"
./aevc ai improve examples/stdlib.aev -o stdlib-improved.aev --focus "Reduce allocations without changing behavior"
./aevc ai fix broken.aev -o repaired.aev
./aevc ai explain stdlib-improved.aev
```

Recommendations cover correctness, security, stability, readability and performance, with suggested changes and verification steps. `improve` produces a complete alternative file rather than altering your original. A successful compiler check is not proof of semantic equivalence, security or better performance. Review, test and time both versions using the same inputs, optimization flags and numerical semantics.

To give the model actual local C comparison timings:

```sh
mkdir -p build
python3 bench/run.py --backend llvm --rows 5000000 --rounds 31 --json build/bench.json
./aevc ai suggest examples/maps.aev --benchmark build/bench.json --focus "Find bottlenecks and propose equivalent faster kernels"
./aevc ai improve examples/maps.aev -o maps-improved.aev --benchmark build/bench.json --focus "Keep integer results identical"
```

On macOS add `--llvm-cc cc` to the benchmark command. Python is optional and is only needed for this benchmark harness. The benchmark file is reference data, not verified or executed by the assistant. The model is instructed not to invent timings; independently verify its claims. The existing compiler benchmark harness compares its bundled workloads, not arbitrary generated files.

## 6. Work with modules

Source files are shared explicitly, not discovered by scanning a repository. For example, from `examples/project`:

```sh
../../aevc ai suggest main.aev --context lib/math.aev
../../aevc ai improve main.aev --context lib/math.aev -o improved.aev
../../aevc check improved.aev
```

Repeat `--context FILE.aev` for each directly or transitively imported module. The assistant checks a draft against in-memory snapshots of precisely these modules with the ordinary compiler importer. Relative import names must resolve under the draft directory and match the explicitly supplied paths; it cannot read additional files or import outside the draft root. Keep the output in the original entry's directory to preserve the imports. The model returns one entry file per command, not changes to all modules. Recheck the real on-disk project after saving, especially if modules changed or use symlinks.

## 7. Options and data handling

| Command | Result |
| --- | --- |
| `ai code "task" -o file.aev` | Generate a checked draft with automatic repairs |
| `ai develop "task" -o file.aev` | Generate, review, revise and report |
| `ai evolve source.aev -o improved.aev` | Improve, review, revise and report |
| `ai fix source.aev -o fixed.aev` | Repair existing source into a new file |
| `ai improve source.aev -o improved.aev` | Generate a proposed improved implementation |
| `ai suggest source.aev` | Return recommendations without modifying files |
| `ai explain source.aev` | Return an explanation |

- `--provider ollama\|openai`, `--endpoint URL`, `--model MODEL`, `--timeout-ms 1..300000` (per request, default 120000).
- `--focus TEXT` adds a user goal. `--benchmark FILE.json` adds benchmark context to suggest, improve, develop or evolve.
- Up to 16 explicitly selected context modules, 128 KiB per input file and 256 KiB combined file content.
- Inputs and requested context are sent to the configured endpoint. Source, diagnostics and benchmark data may contain sensitive details. Do not select files with secrets. Use a local model for confidential code. No shell tools, recursive source crawling, autonomous execution, in-place editing or Git operations are performed.
- Configure a compatible remote service with `AEVRIX_AI_PROVIDER=openai`, `AEVRIX_AI_ENDPOINT` (full chat-completions URL), `AEVRIX_AI_MODEL`, and `AEVRIX_AI_API_KEY` (environment only). Bearer credentials require HTTPS. No redirects. Ollama uses the full `/api/chat` URL.

## 8. Docker

The repository includes a private Ollama service and developer container. Follow [AI and deployment](Web-and-Deployment) for installing a model. From the repository root:

```sh
docker compose --profile developer run --rm aevrix ai develop "Write a CLI that prints prime numbers" -o primes.aev
docker compose --profile developer run --rm aevrix ai suggest primes.aev
docker compose --profile developer run --rm aevrix ai improve primes.aev -o primes-improved.aev
```

The files are stored in the mounted `work/` directory. The same safeguards apply. The test suite uses deterministic mock model responses to exercise both API formats and repair logic; real model outputs depend on the selected model and service.

---

[Home](Home) · [Examples](Examples-Index) · [AI applications](AI-Applications)
