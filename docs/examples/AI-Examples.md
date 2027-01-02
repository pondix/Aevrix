# AI chat, embeddings and development

[Back to examples](../EXAMPLES.md)

Run commands from the extracted Aevrix source repository root. Bootstrap once with `sh install.sh` (macOS/Linux) or `.\install.cmd` (Windows PowerShell, with a matching C/C++ toolchain installed). On macOS/Linux: `export PATH="$PWD/bin:$PATH"`; on Windows PowerShell: `$env:Path = "$PWD\bin;$env:Path"`. Make the output directory using `mkdir -p build` or `New-Item -ItemType Directory -Force build`. Windows x86-64 and ARM64 are native CI targets; see the qualification report for commit-specific results. Use the actual installed toolchain and optional client libraries from the platform guide. All examples compile without Python; the optional database bridge and development CGI adapter require Python.

### AI-assisted code generation (not a language dependency)

Start Ollama separately and install a compatible model, then replace MODEL with its actual name. On macOS/Linux:
```sh
export AEVRIX_AI_MODEL='MODEL'
aevc ai develop "Write a CLI that validates JSON" -o validator.aev
aevc ai suggest validator.aev --focus "Review error handling"
aevc ai evolve validator.aev -o validator-improved.aev
aevc check validator.aev
aevc build validator.aev -o build/validator --release
```
On Windows PowerShell set `$env:AEVRIX_AI_MODEL = 'MODEL'` and output to `build/validator.exe`. The compiler automatically retries rejected model drafts (three attempts by default). Suggestions are read-only; improved drafts use a new filename. Develop and evolve add bounded review-and-revision cycles and an advisory Markdown report. Review AI-generated source before building or running it. AI requests send the entered prompt and code context to the configured endpoint. Do not send secrets. For local or containerized AI development, read the repository's docs/AI-AND-DEPLOYMENT.md. Live models and actual Docker deployment remain unqualified.

### Local Ollama chat

Requires an installed Ollama chat model and running service. Replace MODEL with the installed model; AEVRIX_AI_ENDPOINT optionally selects a trusted full /api/chat URL.

**Requires external service; compile-checked, live run not verified.**

File: `examples/ai_chat.aev`

```aevrix
// Run: ./chat MODEL "your prompt"
// Requires an already-running local or private-network Ollama service.
let endpoint = env("AEVRIX_AI_ENDPOINT")
var url = "http://127.0.0.1:11434/api/chat"
if (length(endpoint) > 0) { url = endpoint; }
print(ollama_chat(url, arg(1), arg(2), 120000))
```

**macOS / Linux**

```sh
aevc check examples/ai_chat.aev
aevc build examples/ai_chat.aev -o build/chat --release
./build/chat MODEL "Explain a binary search."
```

**Windows PowerShell**

```powershell
aevc check examples/ai_chat.aev
aevc build examples/ai_chat.aev -o build/chat.exe --release
.\build\chat.exe MODEL "Explain a binary search."
```

**Expected output** (when prerequisites are met):

```text
A model-generated answer; wording varies.
```


### Compatible model API

Set AEVRIX_AI_ENDPOINT to the full HTTPS chat-completions endpoint, AEVRIX_AI_MODEL to a permitted model and securely configure AEVRIX_AI_API_KEY.

**Requires external service; compile-checked, live run not verified.**

File: `examples/ai_compatible.aev`

```aevrix
// Set AEVRIX_AI_ENDPOINT to the full HTTPS chat-completions endpoint,
// AEVRIX_AI_API_KEY to the token and AEVRIX_AI_MODEL to a permitted model.
print(llm_chat(env("AEVRIX_AI_ENDPOINT"), env("AEVRIX_AI_API_KEY"), env("AEVRIX_AI_MODEL"), arg(1), 120000))
```

**macOS / Linux**

```sh
aevc check examples/ai_compatible.aev
aevc build examples/ai_compatible.aev -o build/compatible --release
./build/compatible "Explain a binary search."
```

**Windows PowerShell**

```powershell
aevc check examples/ai_compatible.aev
aevc build examples/ai_compatible.aev -o build/compatible.exe --release
.\build\compatible.exe "Explain a binary search."
```

**Expected output** (when prerequisites are met):

```text
A model-generated answer; wording varies.
```


### Local model embeddings

Requires Ollama and a compatible embedding model. Replace MODEL with the installed embedding model. Prints dimension and Euclidean norm.

**Requires external service; compile-checked, live run not verified.**

File: `examples/ai_embeddings.aev`

```aevrix
// Local Ollama endpoint /api/embed and an installed embedding model.
let v = ollama_embed("http://127.0.0.1:11434/api/embed", arg(1), arg(2), 120000)
print(size_f64(v))
print(math_sqrt(dot_f64(v, v)))
```

**macOS / Linux**

```sh
aevc check examples/ai_embeddings.aev
aevc build examples/ai_embeddings.aev -o build/embeddings --release
./build/embeddings MODEL "hello world"
```

**Windows PowerShell**

```powershell
aevc check examples/ai_embeddings.aev
aevc build examples/ai_embeddings.aev -o build/embeddings.exe --release
.\build\embeddings.exe MODEL "hello world"
```

**Expected output** (when prerequisites are met):

```text
Two numeric values depending on model and prompt.
```

