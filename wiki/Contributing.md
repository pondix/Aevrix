# Contributing, development and roadmap

## Development workflow

1. Start from the public source checkout and a matching native toolchain.
2. Add a minimal regression test demonstrating the bug or new behavior.
3. Implement and review the change, keeping the runtime source and embedded runtime in sync when applicable.
4. Check the source, regenerate reference-derived Wiki pages (`python3 docs/wiki_handbook.py`), and regenerate the source manifest according to the release process.
5. Run smoke, tutorial checks, full qualification and appropriate live-service fixtures.
6. For performance changes, keep the old compiler and compare identical data, math semantics and worker policy. Record improvements and regressions, not only favorable cases.

### Documentation maintenance

The canonical Markdown references live in `docs/`. The Wiki handbook combines maintained reference chapters and curated navigation. Run:

```sh
python3 docs/wiki_handbook.py
python3 docs/wiki_handbook.py --check
python3 documentation_check.py
```

The existing source example catalog owns the generated tutorial listings. Update the actual example sources instead of editing snippets independently; rerun `python3 docs/example_catalog.py` when changing the tutorial catalog.

## Engineering priorities

The project aims to improve native performance, portability and developer ergonomics. Planned capabilities include whole-language direct LLVM code generation, GPU compilation, native async I/O scheduling, remote package registry/version resolution, automatic native database pooling, richer exception handling/ownership analysis, and production-native HTTP serving. These are roadmap items, not currently available features. See [runtime contracts](Runtime-and-Safety) and [release qualification](Release-Qualification) for actual supported behavior.

Use [GitHub issues](https://github.com/pondix/Aevrix/issues) for reproducible bugs and feature proposals. Source is released under [Apache-2.0](https://github.com/pondix/Aevrix/blob/main/LICENSE).

---

[Home](Home) · [Examples](Examples-Index) · [Compiler architecture](Compiler-Architecture) · [Release qualification](Release-Qualification)
