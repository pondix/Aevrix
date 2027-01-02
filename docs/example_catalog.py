"""Generate repository and Wiki tutorials from actual .aev files."""
import json
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent

def tutorial(name, title, source, description, expected, *, args='', kernels='', extra='', service=False, check_args=None, run_env=None, check_input=None):
    return dict(name=name,title=title,source=source,description=description,expected=expected,args=args,kernels=kernels,extra=extra,service=service,check_args=check_args,run_env=run_env or {},check_input=check_input)

T = 'examples/tutorials/'
E = 'examples/'
GROUPS = [
    ('language-examples', 'Language basics and CLI', 'Language-Examples', [
        tutorial('hello','Hello world',T+'hello.aev','A complete native program in one line; no main function or semicolon.','Hello, Aevrix!'),
        tutorial('functions','Functions, recursion and range loops',T+'functions.aev','Define a typed function, call it recursively and use a mutable accumulator. range(1, 6) excludes 6.','120\n15'),
        tutorial('modern','Everyday language features',T+'modern.aev','Use checked compound assignments, type-resolved array helpers, multi-value printing, explicit signed literals and stepped loops.','Items: 3 Total: 65\nBalance: -7\n0\n2\n4\n6'),
        tutorial('interactive','Interactive terminal input',T+'interactive.aev','Type Nick at the prompt and press Enter. Input returns a string; assertions terminate on failure.','Your name: Hello, Nick',check_input='Nick\n'),
        tutorial('records','Records and field updates',T+'records.aev','Define a value-type struct, construct it, update a mutable field and pass it to a typed function.','Notebook 72'),
        tutorial('generics','Statically specialized generic functions',T+'generics.aev','Explicit type arguments specialize a generic function to each concrete type; the compiler type-checks each instance.','42\n5\nHiHi'),
        tutorial('results','Recoverable parsing errors',T+'results.aev','Inspect .ok before .value on a parsing result instead of terminating the process when the input is invalid.','Value: -42\nInvalid number'),
        tutorial('tasks','Asynchronous native compute tasks',T+'tasks.aev','Spawn two scalar-only task functions on separate native threads, then join with await. Work is concurrent and task functions cannot perform I/O or access managed objects.','499999500000 1999999000000'),
        tutorial('add','Command-line arguments',T+'arguments.aev','argc() includes the executable; arg(1) and arg(2) are the arguments. Inputs must be unsigned integers. An invalid numeric string terminates with a diagnostic.','42',args='19 23',check_args=['19','23']),
        tutorial('project','Multi-file modules',E+'project/main.aev','The import loads a sibling declaration-only module. Top-level statements run in the entry file; save both files in their indicated directories.','55\n144',extra=E+'project/lib/math.aev'),
    ]),
    ('data-examples','Arrays, numeric processing and files','Data-Examples',[
        tutorial('arrays','Array indexing and sorting',T+'arrays.aev','Create an array literal, sort in place, read through checked indexing, and iterate directly over values.','2\n9\n22'),
        tutorial('dictionaries','Typed dictionaries',T+'dictionaries.aev','A dynamically sized, string-keyed u64 dictionary. Use bracket access, compound assignment, len and a default for missing keys.','Apples: 12\nKinds: 2\nPears: 0'),
        tutorial('numbers','Vector mathematics',T+'numerical.aev','Compute the Euclidean norm of a vector and a power using f64 arithmetic.','13\n8'),
        tutorial('json','Parse structured JSON',T+'json.aev','Validate JSON, extract a string and convert an array to typed floating-point values.','Aevrix\n9'),
        tutorial('files','File input and output',T+'files.aev','Writes then appends to the specified disposable file. The file is overwritten; use the build directory, not an existing data file.','Aevrix rocks!\n13',args='build/example-note.txt',check_args=['example-note.txt']),
        tutorial('pipeline','Map across arrays with fused kernels',E+'array_pipeline.aev','Attach the kernel module using --kernels. The map performs XOR and multiplication on each pair of elements. Both source files are required.','21\n12',kernels=E+'maps.aev'),
        tutorial('aggregate','Reduction and native kernel interop',E+'hybrid.aev','Call the moments kernel from a general program. For [1,2,3,4], sum + sum of squares is 40. Both source files are required.','40',kernels=E+'analytics.aev'),
    ]),
    ('database-examples','Databases and SQL','Database-Examples',[
        tutorial('sqlite','SQLite persistent file',E+'database.aev','Requires a loadable SQLite 3.37+ library. Creates a table, inserts a bound string and reads it back. Use a disposable database file.','1\nHello from Aevrix',args='build/example-notes.sqlite',check_args=['example-notes.sqlite']),
        tutorial('transactions','SQLite transactions',E+'transactions.aev','A scoped in-memory connection commits one write and rolls back another. Requires SQLite.','1\ncommitted'),
        tutorial('prepared','SQLite prepared statements and typed parameters',E+'prepared.aev','Bind four parameters, reuse the statement in a transaction, then read the last row. Requires SQLite.','999\nitem-999\n1.5\ntrue'),
        tutorial('mysql','MySQL: parameterized SELECT',T+'mysql.aev','Install the matching native client. Configure APP_DB_NAME, AEVRIX_MYSQL_HOST, AEVRIX_MYSQL_PORT, AEVRIX_MYSQL_USER and AEVRIX_MYSQL_PASSWORD. Use an isolated read-only user; the expected result requires a working server.','Hello',service=True),
        tutorial('mariadb','MariaDB: parameterized SELECT',T+'mariadb.aev','Uses the same native client settings as MySQL. Point AEVRIX_MYSQL_* and APP_DB_NAME at the MariaDB test server.','Hello',service=True),
        tutorial('postgresql','PostgreSQL: parameterized SELECT',T+'postgresql.aev','Install libpq and set APP_PG_CONN to a valid libpq connection string for an isolated test server. Configure TLS in the connection and keep credentials outside source.','Hello',service=True),
        tutorial('sqlserver','SQL Server through ODBC',T+'sqlserver.aev','Install the optional database bridge and an appropriate OS ODBC driver. Set APP_ODBC to a valid SQL Server connection string.','Hello',service=True),
        tutorial('odbc','Generic ODBC',T+'odbc.aev','Install the optional bridge and the correct ODBC driver, then set APP_ODBC. Adjust the SELECT for databases that require a FROM clause.','Hello',service=True),
        tutorial('oracle','Oracle',T+'oracle.aev','Install the optional bridge. Set APP_ORACLE_DSN and securely provide AEVRIX_ORACLE_USER and AEVRIX_ORACLE_PASSWORD.','Hello',service=True),
        tutorial('clickhouse','ClickHouse',T+'clickhouse.aev','Install the optional bridge. Set APP_CH_URL to the HTTP(S) URL of an isolated ClickHouse database; use TLS and a test account.','Hello',service=True),
        tutorial('mongodb','MongoDB ping',T+'mongodb.aev','Install the optional bridge. Set APP_MONGO_URI to an authorized MongoDB URI with a default database (database name in URI).','A JSON document with an ok field indicating success.',service=True),
        tutorial('redis','Redis ping',T+'redis.aev','Install the optional bridge. Set APP_REDIS_URL to an authorized Redis URL; use the encrypted rediss scheme where required.','A JSON-encoded successful PING response (driver representation may vary).',service=True),
    ]),
    ('web-examples','HTTP and web applications','Web-Examples',[
        tutorial('http','Call a JSON HTTP endpoint',T+'http.aev','Requires native libcurl. Use a trusted endpoint that returns {"status":"ok"}. The example is verified against a local test fixture; replace the URL with your own service at deployment.','ok',args='http://127.0.0.1:8085/health',check_args=['{fixture}']),
        tutorial('web','Native CGI web application',E+'web.aev','Run through a CGI-capable server rather than a static asset host. The executable emits CGI response headers and a JSON health body.','Status: 200 OK\nContent-Type: application/json\n\n{"status":"ok"}',run_env={'PATH_INFO':'/health'}),
    ]),
    ('ai-examples','AI chat, embeddings and development','AI-Examples',[
        tutorial('chat','Local Ollama chat',E+'ai_chat.aev','Requires an installed Ollama chat model and running service. Replace MODEL with the installed model; AEVRIX_AI_ENDPOINT optionally selects a trusted full /api/chat URL.','A model-generated answer; wording varies.',args='MODEL "Explain a binary search."',service=True),
        tutorial('compatible','Compatible model API',E+'ai_compatible.aev','Set AEVRIX_AI_ENDPOINT to the full HTTPS chat-completions endpoint, AEVRIX_AI_MODEL to a permitted model and securely configure AEVRIX_AI_API_KEY.','A model-generated answer; wording varies.',args='"Explain a binary search."',service=True),
        tutorial('embeddings','Local model embeddings',E+'ai_embeddings.aev','Requires Ollama and a compatible embedding model. Replace MODEL with the installed embedding model. Prints dimension and Euclidean norm.','Two numeric values depending on model and prompt.',args='MODEL "hello world"',service=True),
    ]),
]
START = '''Run commands from the extracted Aevrix source repository root. Bootstrap once with `sh install.sh` (macOS/Linux) or `.\\install.cmd` (Windows PowerShell, with a matching C/C++ toolchain installed). On macOS/Linux: `export PATH="$PWD/bin:$PATH"`; on Windows PowerShell: `$env:Path = "$PWD\\bin;$env:Path"`. Make the output directory using `mkdir -p build` or `New-Item -ItemType Directory -Force build`. Windows x86-64 and ARM64 are native CI targets; see the qualification report for commit-specific results. Use the actual installed toolchain and optional client libraries from the platform guide. All examples compile without Python; the optional database bridge and development CGI adapter require Python.'''

BRIDGE = '''For SQL Server, generic ODBC, Oracle, ClickHouse, MongoDB and Redis, first install the optional dependencies:
```sh
python3 -m pip install -r requirements-connectors.txt
export AEVRIX_DB_BRIDGE="$PWD/runtime/db_bridge.py"
```
PowerShell:
```powershell
python -m pip install -r requirements-connectors.txt
$env:AEVRIX_DB_BRIDGE = (Resolve-Path runtime/db_bridge.py).Path
```
Configure only your intended connector's environment variables via a secret manager or shell. The release workflow tests dedicated live PostgreSQL, MySQL, MariaDB, SQL Server, ODBC, Oracle, ClickHouse, MongoDB and Redis services. Tutorial source checks and live integration checks are separate; use the qualification report for commit-specific evidence.'''
AI = '''### AI-assisted code generation (not a language dependency)

Start Ollama separately and install a compatible model, then replace MODEL with its actual name. On macOS/Linux:
```sh
export AEVRIX_AI_MODEL='MODEL'
aevc ai generate "Write a CLI that validates JSON" -o validator.aev
aevc check validator.aev
aevc build validator.aev -o build/validator --release
```
On Windows PowerShell set `$env:AEVRIX_AI_MODEL = 'MODEL'` and output to `build/validator.exe`. Review AI-generated source before building or running it. AI requests send the entered prompt and code context to the configured endpoint. Do not send secrets. For local or containerized AI development, read the repository's docs/AI-AND-DEPLOYMENT.md. Live models and actual Docker deployment remain unqualified.'''

WEB = '''### Local HTTP fixture and CGI development

For the HTTP sample, use the built-in CGI health application as a local fixture. In a separate terminal, from the repository root:
```sh
aevc build examples/web.aev -o build/web.cgi
python3 web/serve.py build/web.cgi --port 8085
```
On Windows build `build/web.exe` and use `python web/serve.py build/web.exe --port 8085`. Open http://127.0.0.1:8085/health; stop with Ctrl+C. This adapter is for local development only. For a direct CGI output check on macOS/Linux use `PATH_INFO=/health ./build/web`; in PowerShell set `$env:PATH_INFO = '/health'` before running `.\\build\\web.exe`. Production deployment requires a separately configured CGI/WSGI server and reverse proxy.'''

PACKAGES = """### Local packages (native CLI)

From the repository root with aevc on PATH, create a disposable project inside build:
```sh
mkdir -p build/package-demo
cd build/package-demo
aevc pkg init demo
aevc pkg add metrics ../../examples/package-library/metrics.aev
aevc pkg list
```
In PowerShell use `New-Item -ItemType Directory -Force build/package-demo` instead of mkdir -p. Save the following as main.aev:
```aevrix
import "packages/metrics/metrics.aev"
print(total_price(12, 6))
```
Run `aevc pkg run --release` (expected output: 72). `aevc pkg check` checks the entry, `aevc pkg build --release` generates an executable, and `aevc pkg remove metrics` removes the vendored copy. Removing a dependency does not edit your source. The tool copies the complete local .aev import graph, never downloads packages, and does not overwrite existing dependencies. Keep aevrix.pkg and packages/ in version control for reproducible source snapshots. There is no remote registry or automatic version resolver in this revision."""
def commands(t):
    flags=f' --kernels {t["kernels"]}' if t['kernels'] else ''
    arg=' '+t['args'] if t['args'] else ''
    posix=f'aevc check {t["source"]}{flags}\naevc build {t["source"]}{flags} -o build/{t["name"]} --release\n'
    windows=f'aevc check {t["source"]}{flags}\naevc build {t["source"]}{flags} -o build/{t["name"]}.exe --release\n'
    if t['name']=='web':
        posix += 'PATH_INFO=/health ./build/web'
        windows += "$env:PATH_INFO = '/health'\n.\\build\\web.exe"
    else:
        posix += f'./build/{t["name"]}{arg}'
        windows += f'.\\build\\{t["name"]}.exe{arg}'
    return posix,windows

def snippets(t):
    return [(g,(ROOT/g).read_text().rstrip()) for g in [t['source'],t['extra'],t['kernels']] if g]

def markdown(t):
    posix,windows=commands(t)
    status='Requires external service; compile-checked, live run not verified.' if t['service'] else 'Runnable locally with listed prerequisites.'
    s=f'### {t["title"]}\n\n{t["description"]}\n\n**{status}**\n\n'
    for path,code in snippets(t):
        s+=f'File: `{path}`\n\n```aevrix\n{code}\n```\n\n'
    s+=f'**macOS / Linux**\n\n```sh\n{posix}\n```\n\n**Windows PowerShell**\n\n```powershell\n{windows}\n```\n\n**Expected output** (when prerequisites are met):\n\n```text\n{t["expected"]}\n```\n\n'
    return s

def generate():
    wiki=ROOT/'wiki';wiki.mkdir(exist_ok=True)
    docs=ROOT/'docs'/'examples';docs.mkdir(exist_ok=True)
    links='\n'.join(f'- [{title}]({page}.md)' for _,title,page,_ in GROUPS)
    wiki_links='\n'.join(f'- [{title}]({page})' for _,title,page,_ in GROUPS)
    home='# Aevrix coding examples\n\n'+START+'\n\n## Tutorials\n\n'+wiki_links+'\n\n## Status\n\nAevrix is a GA candidate. These tutorials use actual source files; availability of external services and target OS qualification are separate.\n'
    (wiki/'Home.md').write_text(home)
    (wiki/'_Sidebar.md').write_text('## Aevrix Wiki\n\n- [Home](Home)\n'+wiki_links+'\n')
    (wiki/'_Footer.md').write_text('Aevrix • Apache-2.0 • Open-source programming language.\n')
    index='# Coding examples\n\n'+START+'\n\n'+links.replace('](','](examples/')+'\n\nFor the ready-to-run source, see [examples/](../examples/). Contributors can run `python3 examples/check_examples.py` to compile the full catalog and run the local examples. The runner does not contact external databases or model providers.\n'
    (ROOT/'docs/EXAMPLES.md').write_text(index)
    repo='# Runnable Aevrix examples\n\n'+START+'\n\nRead the [coding examples guide](../docs/EXAMPLES.md) for all complete program listings, exact commands, dependencies and expected output.\n\n| Example | Source |\n|---|---|\n'
    for g,title,page,rows in GROUPS:
        pre=BRIDGE if g=='database-examples' else WEB if g=='web-examples' else AI if g=='ai-examples' else PACKAGES if g=='language-examples' else ''
        wiki_page='# '+title+'\n\n[Back to home](Home)\n\n'+START+'\n\n'+(pre+'\n\n' if pre else '')+'\n'.join(markdown(t) for t in rows)
        (wiki/(page+'.md')).write_text(wiki_page)
        (docs/(page+'.md')).write_text(wiki_page.replace('[Back to home](Home)','[Back to examples](../EXAMPLES.md)',1))
        for t in rows:
            src=t['source'].removeprefix('examples/')
            repo+=f'| {t["title"]} | [`{src}`]({src}) |\n'
    (ROOT/'examples/README.md').write_text(repo)
    print(f'Generated {sum(len(r) for _,_,_,r in GROUPS)} tutorials in {len(GROUPS)} categories.')
if __name__=='__main__':generate()
