# Native AI, local development and deployment

See [complete runnable examples](EXAMPLES.md) for AI chat, compatible APIs, embeddings, HTTP, database connections and general-purpose programs.

## Installation

The production-targeted compiler is a native C++17 executable, not an embedded Python interpreter. Bootstrap once:

macOS (Intel/Apple Silicon) and Linux:
```sh
sh install.sh
export PATH="$PWD/bin:$PATH"
aevc --version
sh smoke.sh
```

Windows (PowerShell; MinGW-w64 GCC/G++ on PATH):
```powershell
.\install.cmd
$env:Path = "$PWD\bin;$env:Path"
aevc --version
.\smoke.cmd
```

The native compiler is relocatable: copy bin/aevc (or aevc.exe) to a directory on PATH after building for that platform. Runtime C sources are embedded. The current backend needs a system GCC or Clang toolchain to produce executables. Python is optional for the extended QA harness, benchmarking and the existing Python-based database/WSGI adapters, never required for compiler use, native docs, SQLite or AI. Linux x86_64 is verified; macOS/Windows/ARM64 require real host verification. The direct full LLVM backend and self-hosting are not implemented in RC3.

## AI code assistant

Run an Ollama service separately and install a code-capable model that fits your hardware. Use `ollama list` to see installed models; if none is present, choose a compatible model and run `ollama pull MODEL` before using it. Model names are not hard-coded: set the actual installed model name. On localhost (or a private network), the default chat endpoint is http://127.0.0.1:11434/api/chat.

```sh
export AEVRIX_AI_MODEL='YOUR_INSTALLED_MODEL'
aevc ai generate "Write a command line program that validates a JSON file" -o validator.aev
aevc check validator.aev
aevc build validator.aev --release
```

The model sees the complete actual builtin signature list and syntax guidance. The native compiler strips a simple Markdown fence if present, validates the generated draft, and refuses to overwrite an existing file. Invalid source is printed to stdout alongside diagnostics; no output file is created. The assistant does not execute the generated code. Read and review every draft before building or running it.

```sh
aevc ai explain examples/stdlib.aev
aevc ai fix broken.aev -o repaired.aev
aevc ai --help
```

For any OpenAI-compatible chat-completions provider, configure the exact full HTTPS endpoint, model name and a valid token using environment variables:
```sh
export AEVRIX_AI_PROVIDER=openai
export AEVRIX_AI_ENDPOINT='https://your-provider.example/v1/chat/completions'
export AEVRIX_AI_MODEL='YOUR_MODEL'
# Set AEVRIX_AI_API_KEY securely in your shell or secret manager.
aevc ai generate "Write a safe text-file utility" -o utility.aev
```

The CLI sends your instruction, syntax/API context, and (for explain/fix) the named source to the configured endpoint. Ollama is local by default; remote providers receive the submitted data. It does not collect source from other directories or run code. It never writes secrets to source. APIs are synchronous, single-response calls, not streaming or multimodal; provider-specific behavior and live models need testing. For local services, do not expose unauthenticated inference endpoints to public networks.

## Native HTTP, JSON, LLM and embeddings APIs

The runtime loads a compatible native libcurl dynamically (Linux libcurl.so.4, macOS system libcurl, Windows libcurl.dll/libcurl-4.dll). No headers are required for an application build. If the library is not discoverable, set AEVRIX_CURL_LIBRARY to its absolute path. Install the matching architecture DLL and dependencies on Windows; use system trusted library locations. API actions:
- http_get(url, bearer_token, timeout_ms) -> str
- http_post_json(url, bearer_token, body, timeout_ms) -> str
- llm_chat(full_chat_endpoint, bearer_token, model, prompt, timeout_ms) -> str
- ollama_chat(full_api_chat_endpoint, model, prompt, timeout_ms) -> str
- llm_embed(full_embeddings_endpoint, bearer_token, model, input, timeout_ms) -> f64s
- ollama_embed(full_api_embed_endpoint, model, input, timeout_ms) -> f64s

Use an empty bearer string for unauthenticated local HTTP. Nonempty bearer credentials require HTTPS; no redirects; certificate verification stays enabled. HTTP failures, non-2xx responses, invalid JSON, unavailable model responses and timeouts terminate with a diagnostic. Maximum response and JSON size 16 MiB; timeout 1–300,000 ms. Credential headers are not printed. Network services and TLS trust stores are supplied by the deployment. DNS, infrastructure, provider safety and service limits remain external. JSON support validates UTF-8/escaping, bounds nesting to 64 and supports safe typed extraction. Strings cannot contain NUL; object lookup returns first matching key. Do not feed untrusted arbitrary URLs or SQL into privileged applications.

Examples: examples/ai_chat.aev, examples/ai_compatible.aev, examples/ai_embeddings.aev. Local mock tests exercise four endpoint schemas, no live model quality or throughput claim.

## Docker developer workflow

Docker Compose is optional. From the release directory:
```sh
export AEVRIX_UID=$(id -u)
export AEVRIX_GID=$(id -g)
export AEVRIX_AI_MODEL='YOUR_INSTALLED_MODEL'
docker compose up -d ollama
docker compose exec ollama ollama pull "$AEVRIX_AI_MODEL"
docker compose --profile developer build aevrix
docker compose --profile developer run --rm aevrix ai generate "Write a CLI that prints prime numbers" -o primes.aev
docker compose --profile developer run --rm aevrix check primes.aev
docker compose --profile developer run --rm aevrix build primes.aev --release
```

The generated source and Linux executable are in work/. Review source before running. The compiled executable is for the container architecture/OS, not a native macOS/Windows binary. Run it inside the same image:
```sh
docker compose --profile developer run --rm --entrypoint /work/primes aevrix
docker compose down
```

The Ollama service is private to the Compose network; it has no published host port. Model downloads require network access, disk space and RAM. Choose a model appropriate for your hardware; some models have separate licenses. Set OLLAMA_IMAGE to a pinned tested image digest for reproducibility. Docker configuration is supplied but has not been run in the current environment.

For a compiler-only container without AI:
```sh
docker build -t aevrix:rc3 .
docker run --rm --user "$(id -u):$(id -g)" -v "$PWD/work:/work" aevrix:rc3 --version
docker run --rm --user "$(id -u):$(id -g)" -v "$PWD/work:/work" aevrix:rc3 build app.aev --release
```

## Deploy

Native executables can be copied to compatible ABI hosts; their optional database and HTTP client libraries need to be installed only when those APIs are used. Build for the deployment target; do not copy macOS/Windows/Linux binaries across OSes. Use a standard reverse proxy and an independently qualified CGI or WSGI server for web applications.

The full Python-based QA harness is optional for contributors: python3 qualify.py --benchmark. A strict production designation requires the specified cross-platform, live database, leak-check and independent review evidence.
