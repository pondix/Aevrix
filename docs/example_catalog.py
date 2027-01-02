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
        tutorial('composed','Compose reusable maps into one traversal',E+'composed_pipeline.aev','Attach the kernel module. Earlier map declarations are inlined into the final map or reduction, avoiding intermediate arrays; proven length-based indices stay in range. Both source files are required.','110\n0\n20\n0\n200',kernels=E+'composed_kernels.aev'),
        tutorial('aggregate','Reduction and native kernel interop',E+'hybrid.aev','Call the moments kernel from a general program. For [1,2,3,4], sum + sum of squares is 40. Both source files are required.','40',kernels=E+'analytics.aev'),
    ]),
    ('database-examples','Databases and SQL','Database-Examples',[
        tutorial('sqlite', 'SQLite: transactional order processing', E+'database.aev', 'Creates a new disposable SQLite database, batches typed inserts in one transaction, proves rollback, then streams a grouped revenue report. Use a fresh file; do not point at an existing database.', 'Customer: 10 paid cents: 16500\nCustomer: 20 paid cents: 6500\nPaid order count: 3',args='build/example-orders.sqlite',check_args=['example-orders.sqlite']),
        tutorial('transactions', 'SQLite transactions', E+'transactions.aev', 'A scoped in-memory connection commits one write and rolls back another. Requires SQLite.', '1\ncommitted'),
        tutorial('prepared', 'SQLite prepared statements and typed parameters', E+'prepared.aev', 'Bind four parameters, reuse the statement in a transaction, then read the last row. Requires SQLite.', '999\nitem-999\n1.5\ntrue'),
        tutorial('mysql', 'MySQL: streaming customer sales', T+'mysql.aev', 'Install the matching native client. Configure APP_DB_NAME and AEVRIX_MYSQL_HOST/PORT/USER/PASSWORD for the fixture database. Reuse a native session inside a read-only reporting transaction; scope the cursor before issuing the next query.', 'Customer: 10 paid cents: 16500\nCustomer: 20 paid cents: 6500\nPaid order count: 3',service=True),
        tutorial('mariadb', 'MariaDB: grouped revenue and connection reuse', T+'mariadb.aev', 'Use a MariaDB native client and the same AEVRIX_MYSQL_* settings. Set APP_DB_NAME to the disposable fixture database. The cursor streams grouped rows without building an Aevrix array of results.', 'Customer: 10 paid cents: 16500\nCustomer: 20 paid cents: 6500\nPaid order count: 3',service=True),
        tutorial('postgresql', 'PostgreSQL: native streaming report', T+'postgresql.aev', 'Install libpq and set APP_PG_CONN to the authorized libpq DSN for the fixture. The parameter uses $1, while the session retains its connection across statements.', 'Customer: 10 paid cents: 16500\nCustomer: 20 paid cents: 6500\nPaid order count: 3',service=True),
        tutorial('sqlserver', 'SQL Server: bound revenue aggregate', T+'sqlserver.aev', 'Install the optional database bridge and a matching ODBC driver. Set APP_ODBC for the fixture; the aggregate uses one bound status parameter.', 'Paid revenue cents: 23000',service=True),
        tutorial('odbc', 'Generic ODBC: read-only aggregate', T+'odbc.aev', 'Install the bridge and appropriate ODBC driver; set APP_ODBC. Use a SQL-compatible fixture database with the documented schema.', 'Paid revenue cents: 23000',service=True),
        tutorial('oracle', 'Oracle: parameterized revenue calculation', T+'oracle.aev', 'Install the bridge; set APP_ORACLE_DSN and securely provide AEVRIX_ORACLE_USER and AEVRIX_ORACLE_PASSWORD. The Oracle bind placeholder is :1.', 'Paid revenue cents: 23000',service=True),
        tutorial('clickhouse', 'ClickHouse: columnar revenue aggregation', T+'clickhouse.aev', 'Install the bridge, create the MergeTree fixture, and set APP_CH_URL to the authorized HTTPS endpoint with database and credentials. ClickHouse receives a typed {p:String} parameter.', 'Paid revenue cents: 23000',service=True),
        tutorial('mongodb', 'MongoDB: count matching documents', T+'mongodb.aev', 'Install the bridge; set APP_MONGO_URI with the fixture database name. Execute a read-only count command against paid orders.', 'A JSON response with n equal to 3 and ok equal to 1; other server fields vary.',service=True),
        tutorial('redis', 'Redis: fetch application metrics in one command', T+'redis.aev', 'Install the bridge; set APP_REDIS_URL for the fixture database. MGET reads both counters with one Redis request; no keys are modified.', '["3", "23000"]',service=True),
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
    status='Requires the documented external service; compile-checked, live execution of this tutorial not verified.' if t['service'] else 'Runnable locally with listed prerequisites.'
    s=f'### {t["title"]}\n\n{t["description"]}\n\n**{status}**\n\n'
    for path,code in snippets(t):
        s+=f'File: `{path}`\n\n```aevrix\n{code}\n```\n\n'
    s+=f'**macOS / Linux**\n\n```sh\n{posix}\n```\n\n**Windows PowerShell**\n\n```powershell\n{windows}\n```\n\n**Expected output** (when prerequisites are met):\n\n```text\n{t["expected"]}\n```\n\n'
    return s

def generate():
    wiki=ROOT/'wiki';wiki.mkdir(exist_ok=True)
    docs=ROOT/'docs'/'examples';docs.mkdir(exist_ok=True)
    links='\n'.join(f'- [{title}]({page}.md)' for _,title,page,_ in GROUPS)
    index='# Coding examples\n\n'+START+'\n\n'+links.replace('](','](examples/')+'\n\nFor the ready-to-run source, see [examples/](../examples/). Contributors can run `python3 examples/check_examples.py` to compile the full catalog and run the local examples. The runner does not contact external databases or model providers.\n'
    (ROOT/'docs/EXAMPLES.md').write_text(index)
    repo='# Runnable Aevrix examples\n\n'+START+'\n\nRead the [coding examples guide](../docs/EXAMPLES.md) for all complete program listings, exact commands, dependencies and expected output.\n\n| Example | Source |\n|---|---|\n'
    for g,title,page,rows in GROUPS:
        pre=(BRIDGE+'\n\n'+(ROOT/'docs/DATABASE-FIXTURES.md').read_text().split('\n', 1)[1].strip()) if g=='database-examples' else WEB if g=='web-examples' else AI if g=='ai-examples' else PACKAGES if g=='language-examples' else ''
        wiki_page='# '+title+'\n\n[Back to home](Home)\n\n'+START+'\n\n'+(pre+'\n\n' if pre else '')+'\n'.join(markdown(t) for t in rows)
        (wiki/(page+'.md')).write_text(wiki_page)
        (docs/(page+'.md')).write_text(wiki_page.replace('[Back to home](Home)','[Back to examples](../EXAMPLES.md)',1))
        for t in rows:
            src=t['source'].removeprefix('examples/')
            repo+=f'| {t["title"]} | [`{src}`]({src}) |\n'
    (ROOT/'examples/README.md').write_text(repo)
    if __package__:
        from .wiki_handbook import generate as generate_handbook
    else:
        from wiki_handbook import generate as generate_handbook
    generate_handbook()
    print(f'Generated {sum(len(r) for _,_,_,r in GROUPS)} tutorials in {len(GROUPS)} categories.')
if __name__=='__main__':generate()
