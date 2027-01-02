# Web applications and deployment

Aevrix programs compile to native binaries. Choose a matching server architecture and install only the runtime libraries used by the application. The CGI and WSGI adapters are separate from compiled Aevrix application logic; the local development adapter is not a production HTTP server. The examples include bounded input handling, but deploy with a maintained reverse proxy, authentication and TLS appropriate to your workload.

## Web applications

Compile a general function program into a native CGI executable. The operating system or web server starts one program per request. Request metadata is provided as environment variables. Response headers and body are written to stdout.

    fn main() -> void {
        if (env("PATH_INFO") == "/health") {
            write("Status: 200 OK\r\nContent-Type: application/json\r\n\r\n");
            print("{\"status\":\"ok\"}");
        } else {
            write("Content-Type: text/plain; charset=utf-8\r\n\r\n");
            print("Hello from Aevrix");
        }
    }

    ./aevc build examples/web.aev -o build/web.cgi
    python3 web/serve.py build/web.cgi
    curl http://127.0.0.1:8080/health

On Windows, use `build/web.exe` and `python web/serve.py build/web.exe`. The adapter listens on loopback only, limits request body size and application duration, and is for development. It is not a production HTTP server. Standard CGI metadata includes REQUEST_METHOD, PATH_INFO, QUERY_STRING, CONTENT_TYPE and CONTENT_LENGTH; use `read_stdin` for a bounded body.

### General web server deployment

Deploy a compiled executable behind a CGI-capable web server (for example Apache with its CGI module enabled). See `web/apache-example.conf` for a mapping to a restricted executable directory. Use an unprivileged user, trusted configuration, web-server TLS, request limits, secret management and appropriate sanitization. Native FastCGI, in-process async HTTP/routing, built-in TLS and sessions are future work. A bounded WSGI adapter is included for standard application-server hosting.

### WSGI application-server deployment

    python3 -m pip install -r requirements-web.txt
    export AEVRIX_WEB_PROGRAM="$PWD/build/web.cgi"
    export AEVRIX_WEB_TIMEOUT=5
    export AEVRIX_WEB_CONCURRENCY=8
    waitress-serve --listen=127.0.0.1:8080 --call web.wsgi:from_env

Behind a maintained reverse proxy/TLS stack, the adapter executes a trusted CGI program per request. It limits body size to 1 MiB, output to 2 MiB, subprocess duration and concurrent execution; malformed CGI responses are rejected. Local adapter tests passed. The external WSGI server and real production deployment require environment-specific testing. Never expose the compiler or arbitrary untrusted executables through this adapter.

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

The Ollama service is private to the Compose network; it has no published host port. Model downloads require network access, disk space and RAM. Choose a model appropriate for your hardware; some models have separate licenses. Set OLLAMA_IMAGE to a pinned tested image digest for reproducibility. Docker and live AI checks passed for the specific tested commit in [qualification evidence](Performance-Evidence); qualify changed configurations separately.

For a compiler-only container without AI:
```sh
docker build -t aevrix:local .
docker run --rm --user "$(id -u):$(id -g)" -v "$PWD/work:/work" aevrix:local --version
docker run --rm --user "$(id -u):$(id -g)" -v "$PWD/work:/work" aevrix:local build app.aev --release
```

## Deploy

Native executables can be copied to compatible ABI hosts; their optional database and HTTP client libraries need to be installed only when those APIs are used. Build for the deployment target; do not copy macOS/Windows/Linux binaries across OSes. Use a standard reverse proxy and an independently qualified CGI or WSGI server for web applications.

The full Python-based QA harness is optional for contributors: python3 qualify.py --benchmark. A strict production designation requires the specified cross-platform, live database, leak-check and independent review evidence.

---

[Home](Home) · [Examples](Examples-Index) · [Web examples](Web-Examples) · [Runtime and safety](Runtime-and-Safety) · [Canonical repository reference](https://github.com/pondix/Aevrix/blob/main/docs/AI-AND-DEPLOYMENT.md)
