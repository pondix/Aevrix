# GA promotion

The source version is 1.0.0 to ensure the actual versioned bytes are tested; the downloaded candidate is NOT GA. The official GA archive is created only after the guarded workflow succeeds, using those exact bytes and native binaries.

1. Put the contents of the Aevrix-1.0.0 source directory in an authorized GitHub repository root.
2. Enable Actions, allow use of GitHub-hosted Linux, Windows, macOS runners and container images, and configure environment release-approval with required reviewers. The workflow qualifies all six architectures, real PostgreSQL, MySQL, MariaDB, Oracle, SQL Server, PostgreSQL ODBC, ClickHouse, MongoDB and Redis services, Docker, real Ollama chat and embeddings, and LeakSanitizer. Only isolated CI credentials are used. SQL Server and Oracle images have their own licensing terms.
3. Run the workflow without approving promotion first. Examine all job outputs and the exact source_sha256 from a qualification receipt. Independently review security, performance and release readiness. A test failure must be fixed; do not edit receipts or lower the gate.
4. Dispatch Aevrix native release qualification again with approve_release=true only after review, and reviewed_digest equal to the exact reviewed source digest. Leave the environment review protection enabled. The workflow re-runs every native qualification and every live check on the same commit, then requires actual approval and verifies matching binary SHA-256 values before producing the GA source-only ZIP. It does not publish to GitHub Releases automatically.
5. Download the final workflow artifact only if the promote job passes. Do not distribute the candidate as GA.

The source digest is SHA-256 over named implementation, test, workflow and Markdown documentation files. CI receipts are bound to that source, the same workflow run and commit. They are not cryptographic signatures from an independent auditor.

**Local check vs. release:** `python3 qualify.py --benchmark` only prints the local result. Use `--production --evidence-dir PATH` for the separate cross-platform readiness report; only the official guarded packager can approve the archive.
