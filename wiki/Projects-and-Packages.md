# Projects, modules and native packages

Projects use deterministic imports and an explicit, offline vendoring workflow. No remote registry or automatic dependency resolution is required.

## Multi-file projects

Place imports before declarations. A project consists entirely of function modules or entirely of kernel modules. Imported declarations participate in the same project-wide namespace; forward function references are supported. Each file is imported once, independent of how many paths reference it.

    // main.aev
    import "lib/math.aev";
    fn main() -> void {
        print(square(12));
    }

    // lib/math.aev (separate file)
    fn square(x: u64) -> u64 { return x * x; }

    ./aevc check examples/project/main.aev
    ./aevc build examples/project/main.aev -o build/project
    ./build/project

Imports resolve relative to the importing file; use forward slashes and the .aev extension. Relative parent paths are permitted only within the entry file's directory. Absolute paths, symlink escapes, cycles and mixed module kinds are rejected. Limits: 128 files, 32 nesting levels, 2 MiB aggregate source, 250,000 tokens. Duplicate declarations are errors. No external package resolution or separate namespaces are implemented yet. For kernel/function combinations, use `--kernels FILE.aev` (repeatable).


## Local native package manager

No network or Python needed for the package workflow. Run these from a new project directory (with aevc on PATH):

```sh
aevc pkg init my_project
aevc pkg add metrics /path/to/metrics.aev
aevc pkg list
aevc pkg check
aevc pkg run --release
aevc pkg build --release
```

The add command accepts an actual local declaration-only Aevrix entry file, follows its relative imports within its source root, checks the concrete source graph and vendors the .aev files in packages/NAME. It prints the exact import to put at the beginning of main.aev. The source must not define main or have top-level executable statements. Generics are checked on use. Names must begin with a letter/underscore, contain only letters/digits/underscore/hyphen, and be no longer than 64 characters. No existing project files or dependency directories are overwritten. `pkg remove NAME` deletes only the named managed dependency, not source imports; explicitly re-add to replace. Store aevrix.pkg, main.aev and packages/ in version control. The vendored source snapshot is local/offline; there is no remote package registry, signed package distribution, semver resolver or automatic dependency update.

See [coding examples](Examples-Index) for executable sample files and [the compiler reference](Language-Reference) for the full language and flags.

---

[Home](Home) · [Examples](Examples-Index) · [Advanced language](Advanced-Language) · [Language examples](Language-Examples) · [Canonical repository reference](https://github.com/pondix/Aevrix/blob/main/docs/LANGUAGE-REFERENCE.md)
