# HTTP and web applications

[Back to examples](../EXAMPLES.md)

Run commands from the extracted Aevrix source repository root. Bootstrap once with `sh install.sh` (macOS/Linux) or `.\install.cmd` (Windows PowerShell, with a matching C/C++ toolchain installed). On macOS/Linux: `export PATH="$PWD/bin:$PATH"`; on Windows PowerShell: `$env:Path = "$PWD\bin;$env:Path"`. Make the output directory using `mkdir -p build` or `New-Item -ItemType Directory -Force build`. Windows x86-64 and ARM64 are native CI targets; see the qualification report for commit-specific results. Use the actual installed toolchain and optional client libraries from the platform guide. All examples compile without Python; the optional database bridge and development CGI adapter require Python.

### Local HTTP fixture and CGI development

For the HTTP sample, use the built-in CGI health application as a local fixture. In a separate terminal, from the repository root:
```sh
aevc build examples/web.aev -o build/web.cgi
python3 web/serve.py build/web.cgi --port 8085
```
On Windows build `build/web.exe` and use `python web/serve.py build/web.exe --port 8085`. Open http://127.0.0.1:8085/health; stop with Ctrl+C. This adapter is for local development only. For a direct CGI output check on macOS/Linux use `PATH_INFO=/health ./build/web`; in PowerShell set `$env:PATH_INFO = '/health'` before running `.\build\web.exe`. Production deployment requires a separately configured CGI/WSGI server and reverse proxy.

### Call a JSON HTTP endpoint

Requires native libcurl. Use a trusted endpoint that returns {"status":"ok"}. The example is verified against a local test fixture; replace the URL with your own service at deployment.

**Runnable locally with listed prerequisites.**

File: `examples/tutorials/http.aev`

```aevrix
// Pass the URL of a service you control, returning JSON with a status field.
let body = http_get(arg(1), "", 5000)
print(json_string(json_get(body, "status")))
```

**macOS / Linux**

```sh
aevc check examples/tutorials/http.aev
aevc build examples/tutorials/http.aev -o build/http --release
./build/http http://127.0.0.1:8085/health
```

**Windows PowerShell**

```powershell
aevc check examples/tutorials/http.aev
aevc build examples/tutorials/http.aev -o build/http.exe --release
.\build\http.exe http://127.0.0.1:8085/health
```

**Expected output** (when prerequisites are met):

```text
ok
```


### Native CGI web application

Run through a CGI-capable server rather than a static asset host. The executable emits CGI response headers and a JSON health body.

**Runnable locally with listed prerequisites.**

File: `examples/web.aev`

```aevrix
// CGI-compatible native web application.
fn main() -> void {
    let path = env("PATH_INFO");
    if (path == "/health") {
        write("Status: 200 OK\r\nContent-Type: application/json\r\n\r\n");
        print("{\"status\":\"ok\"}");
    } else {
        write("Status: 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\n\r\n");
        print("Hello from Aevrix");
    }
}
```

**macOS / Linux**

```sh
aevc check examples/web.aev
aevc build examples/web.aev -o build/web --release
PATH_INFO=/health ./build/web
```

**Windows PowerShell**

```powershell
aevc check examples/web.aev
aevc build examples/web.aev -o build/web.exe --release
$env:PATH_INFO = '/health'
.\build\web.exe
```

**Expected output** (when prerequisites are met):

```text
Status: 200 OK
Content-Type: application/json

{"status":"ok"}
```

