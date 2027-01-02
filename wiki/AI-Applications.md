# Build applications with native AI, HTTP and JSON

Compiled applications call local or compatible model services via native HTTP/JSON APIs. This is separate from the `aevc ai` developer workflow. Aevrix does not ship model weights or provide a hosted model service.

## Built-in AI for developers and applications

Aevrix has a native coding assistant and runtime integration with an external Ollama or OpenAI-compatible inference service. Python is not required. The model service remains separately installed or containerized; supported model IDs depend on the configured service.

### Local developer assistant (Ollama)

    ollama list # choose an installed model
    export AEVRIX_AI_MODEL='YOUR_INSTALLED_MODEL'
    aevc ai develop "Write a CLI that validates JSON" -o validator.aev
    aevc ai suggest validator.aev --focus "Review speed and error handling"
    aevc ai evolve validator.aev -o validator-improved.aev
    aevc check validator-improved.aev
    aevc ai explain validator.aev
    aevc ai fix broken.aev -o repaired.aev

Default endpoint: `http://127.0.0.1:11434/api/chat`. A code-capable model must already be installed in Ollama. Aevrix checks each generated draft and sends compiler diagnostics back to the model up to three total requests by default (`--attempts 1..5`). `generate` aliases `code`. Repeat `--context FILE.aev` to explicitly share modules; `--benchmark FILE.json` supplies measured data to suggest/improve. Existing files are never overwritten and generated code is not executed. The develop/evolve workflows add bounded reviewer feedback, optional --review-model and a new Markdown report beside each draft. The last checked draft is retained if a revision fails. Optional paired program comparisons require explicit execution consent. See [AI coding and optimization](AI-Coding) for options, scoped imports and verification.

### Compatible remote API

    export AEVRIX_AI_PROVIDER=openai
    export AEVRIX_AI_ENDPOINT='https://your-provider.example/v1/chat/completions'
    export AEVRIX_AI_MODEL='YOUR_MODEL'
    # Set AEVRIX_AI_API_KEY securely in your environment.
    aevc ai generate "Write a numerical CLI" -o calc.aev

PowerShell equivalents use `$env:AEVRIX_AI_MODEL = "YOUR_MODEL"` and similarly for the other environment variables. CLI options: `--provider ollama|openai`, `--endpoint URL`, `--model MODEL`, `--timeout-ms N`. Token from environment only. Never embed tokens in source. Remote endpoints receive the input source and prompt.

### AI directly in your application

    // Run: ./chat MODEL "your prompt"
    // Requires an already-running local or private-network Ollama service.
    fn main() -> void {
        let endpoint = env("AEVRIX_AI_ENDPOINT");
        var url = "http://127.0.0.1:11434/api/chat";
        if (length(endpoint) > 0) { url = endpoint; }
        print(ollama_chat(url, arg(1), arg(2), 120000));
    }

    aevc build examples/ai_chat.aev -o chat --release
    ./chat YOUR_MODEL "Explain a binary search."

### Embeddings in native numeric arrays

    // Local Ollama endpoint /api/embed and an installed embedding model.
    fn main() -> void {
        let v = ollama_embed("http://127.0.0.1:11434/api/embed", arg(1), arg(2), 120000);
        print(size_f64(v));
        print(math_sqrt(dot_f64(v, v)));
    }

Use distinct compatible embedding models and full embedding endpoints. Native `f64s` returns support dot product and kernels for numerical processing. Compatible chat and embeddings also use the `llm_chat` and `llm_embed` APIs with a token. See the full native API reference.


Dependencies: native libcurl with TLS support, an available model service and installed model. Configure an absolute AEVRIX_CURL_LIBRARY path when needed. Responses are synchronous text or embeddings; streaming, tools, images and embedded inference are not yet implemented. AI protocol tests use a local mock service: live model quality, latency and Docker execution remain unverified.


---

[Home](Home) · [Examples](Examples-Index) · [AI coding](AI-Coding) · [AI examples](AI-Examples) · [Web and deployment](Web-and-Deployment) · [Canonical repository reference](https://github.com/pondix/Aevrix/blob/main/docs/LANGUAGE-REFERENCE.md)
