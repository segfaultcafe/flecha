# Flecha

<p align="center">
  <img src="identity/flecha-logo.png" alt="Flecha logo" width="360">
</p>

<p align="center">
  <a href="https://flecha-lang.org/">Website</a> ·
  <a href="https://flecha-lang.org/docs/">Documentation</a> ·
  <a href="https://flecha-lang.org/install/">Install</a> ·
  <a href="https://flecha-lang.org/examples/">Examples</a>
</p>

Flecha is an early-stage, statically typed systems programming language and compiler. It is designed for predictable execution, explicit memory operations, strong diagnostics, and direct access to native targets without a garbage-collected runtime.

The compiler is implemented in modern C++ and currently includes a tokenizer, parser, semantic analyzer, lowering pipeline, LLVM backend, native compiler, runtime support, standard library, and the Longbow package/project tool.

> **Status:** Flecha is under active development. The language specification and several design documents describe intended or experimental behavior; they are not yet a promise of a stable language or ABI.

## Highlights

- Statically typed primitives, functions, enums with exhaustive matching, tuples, structures, arrays, strings, and error values
- Explicit `unsafe` features for raw pointers and allocation
- Checked references and slices, ownership contracts, and definite-assignment analysis
- Structural callable types, closures with explicit capture modes, and
  consuming `once func` values
- Modules and library imports through `root::` and `lib::` paths, with global,
  quiver, and module-private visibility
- First-class `flecha test` and `longbow test` workflows
- Generic standard-library callback algorithms and safe owning arrays
- LLVM IR emission and native executable/object generation
- Human-readable source diagnostics
- A small package/project workflow through `longbow`
- Visual Studio Code and Neovim language-server integration

## Quick start

### Requirements

Build requirements are:

- CMake 3.20 or newer
- A supported C++23 compiler: Clang 17-23, GCC 13-16, or Apple Clang 16-17
- Ninja, or another CMake generator
- LLVM 17 through 23 development libraries and tools

LLVM's `lli` is required for the `llvm-poc` IR smoke target. Neovim is
required only for the editor integration test. Test builds fetch GoogleTest
through CMake unless a local checkout is supplied.
The pinned platform packages, linkers, SDKs, and release baselines are listed
in [`docs/toolchains.md`](docs/toolchains.md).

### Build the compiler

```sh
make build
```

The main compiler is written to `build/flecha`, the project tool to
`build/longbow`, and the language server to `build/src/lsp/flecha-lsp`.

To configure and build directly with CMake:

```sh
cmake -S . -B build -G Ninja -DBUILD_TESTING=OFF
cmake --build build --parallel
```

Create the platform's release archives and native package with:

```sh
cmake --build build --target package
```

The packages contain the Flecha compiler, Longbow, `flecha-lsp`, their required
shared runtime dependencies, the Flecha runtime and standard library,
reference documentation, and Visual Studio Code and Neovim support.
See the [`0.4.2 release notes`](docs/release_0_4_2.md) for supported targets,
installation, migration, and release qualification.

### Install Flecha 0.4.2

The Windows installer and Debian package install `flecha`, `longbow`, and
`flecha-lsp` together. Download them from the
[Flecha 0.4.2 release](https://github.com/segfaultcafe/flecha/releases/tag/v0.4.2)
and verify `SHA256SUMS` or the GitHub build-provenance attestation before
installation:

```text
flecha-0.4.2-windows-x86_64.exe
flecha-0.4.2-linux-x86_64.deb
```

Flecha 0.4.2 Windows artifacts are not Authenticode-signed, so Windows
SmartScreen may display an unrecognized-app warning. Verify a downloaded asset
with GitHub CLI before running it:

```sh
gh attestation verify flecha-0.4.2-windows-x86_64.exe \
  --repo segfaultcafe/flecha
```

Linux and macOS can use the checksum-verifying fallback installer:

```sh
curl --proto '=https' --tlsv1.2 -fsSLO \
  https://github.com/segfaultcafe/flecha/releases/download/v0.4.2/install.sh
sh install.sh
```

The qualified release is also prepared for Homebrew, WinGet, MSYS2 UCRT64,
the Flecha APT repository, and the `flecha-bin` AUR package. See the
[`distribution guide`](docs/distribution.md) for package-manager commands,
portable archives, signing, and promotion status.

### Docker sandbox

Build a disposable container from the current working tree and enter it with:

```sh
make sandbox
make enter-sandbox
```

The sandbox provides the installed Flecha compiler and Longbow, a native
linker, Neovim with Flecha support, and a starter project. See the
[`Docker sandbox guide`](docs/sandbox.md) for lifecycle and configuration
details.

### Install editor support

Each GitHub Release provides `flecha-language-VERSION.vsix` for Visual Studio
Code. Install it on Linux, macOS, or Windows with:

```sh
code --install-extension flecha-language-VERSION.vsix
```

Compiler archives contain the Neovim plugin under
`share/flecha/editors/neovim`; it starts the bundled language server
automatically when the tools remain discoverable. See the
[`editor installation guide`](docs/editors.md) for Neovim commands, checksums,
upgrades, uninstalling, and packaging the VS Code extension from a checkout.

### Check and build a program

Flecha source files use the `.fl` extension. An executable entry module must define either `i32 main()` or `void main()`.

```sh
build/flecha check examples/hello.fl
build/flecha build examples/hello.fl -o build/hello
./build/hello
```

The example prints:

```text
Flecha v0.4: 42
```

The compiler also supports explicit output stages:

```sh
# Emit textual LLVM IR
build/flecha --emit-llvm examples/llvm_poc.fl -o build/llvm_poc.ll

# Emit a native object file
build/flecha --emit-object examples/llvm_poc.fl -o build/llvm_poc.o
```

The complete command-line form is:

```text
flecha <-h|--help>
flecha help [command]
flecha <check|build|test|--emit-llvm|--emit-object> <input.fl> [-o output]
       [--root source-directory] [--lib name=source-directory ...]
       [--package-graph graph.json]
       [--link object-or-library ...]
```

## A small Flecha program

```flecha
module hello;

i32 main() {
    [3]i32 values = [7, 11, 24];
    i32 total = 0;
    for (_, value) := range values {
        total = total + value;
    }

    stdout("Flecha v0.4: ");
    stdoutln(total);
    return 0;
}
```

Source files declare their logical module. Functions place the return type
before the function name, fixed arrays retain their length in the type, and
`range` iteration can destructure each index and value. See [`SPEC.md`](SPEC.md)
for the current syntax and design goals.

Functions may overload by parameter types; return types alone never
distinguish declarations. The selection, safety, foreign-function, and
`stringv` byte-view rules are documented in
[`docs/function_overloading.md`](docs/function_overloading.md).

The standard formatting facade, `{}` replacement syntax, and console-output
behavior are documented in [`docs/formatting.md`](docs/formatting.md).
Command-line argument capture is documented in
[`docs/os.md`](docs/os.md).

## Projects and packages with Longbow

Longbow manages a project described by `longbow.toml`.

```sh
# Create a program project
build/longbow new hello
cd hello

# Check, build, test, or run it from the project directory
../build/longbow check
../build/longbow build
../build/longbow test
../build/longbow run
```

Create a library with `longbow new NAME --lib`, or initialize an existing empty project directory with `longbow init` (and `--lib` for a library). A minimal manifest looks like this:

```toml
[package]
name = "my_program"
version = "0.1.0"
kind = "program"

[dependencies]
```

Dependencies may be recursive local paths, exact Git commits, or owner-scoped
public registry packages. Imports use the local alias on the left, never the
canonical registry identity:

```toml
[dependencies]
math = { path = "../math" }
codec = { git = "https://example.com/team/codec.git", rev = "0123456789abcdef0123456789abcdef01234567" }
json = { package = "flecha/json", version = "^1.2" }
```

Longbow resolves these sources into a package-local alias graph, writes
`longbow.lock`, and verifies shared cache entries before reuse. The compiler
receives the resolved graph and never performs network access.

Longbow's available commands are:

```text
longbow new NAME [--lib]
longbow init [--lib]
longbow add OWNER/PACKAGE@REQUIREMENT [--as ALIAS]
longbow remove ALIAS
longbow fetch [PROJECT]
longbow update [ALIAS]
longbow login
longbow logout
longbow whoami
longbow publish [PROJECT] [--dry-run]
longbow yank VERSION
longbow check|build|run|clean [PROJECT]
longbow test [PROJECT] [--verbose]
longbow run -- [program arguments]
```

`longbow add OWNER/PACKAGE@latest` selects the newest active stable release;
the manifest stores the equivalent `*` requirement and the lockfile records the
exact resolved version.

See [`docs/longbow.md`](docs/longbow.md) for the complete project workflow and
[`docs/package_ecosystem.md`](docs/package_ecosystem.md) for identities, locks,
cache behavior, archives, and the registry protocol.

## Testing

During development, build and validate the affected tests with:

```sh
make test-changed
```

Validate the complete suite, reusing eligible local successful results, with:

```sh
make test
```

Use `make test-full` for a complete uncached integration run, as CI does before
merge. Tests run with four workers by default (`TEST_JOBS=2` lowers the limit).
`make test-plan` explains selection; `make test-runner-self-test` checks the
runner itself. See [the test runner guide](docs/test_runner.md) for selection,
cache invalidation, logs, and measurements.

Useful focused targets include:

```sh
make test-semantic       # Semantic and scope tests
make test-neovim         # Neovim syntax/filetype integration
make package-vscode      # Build and verify the installable VSIX
make test-sanitizers     # AddressSanitizer and UBSan tests
make llvm-poc            # Emit and execute LLVM IR; expects exit code 42
make native-poc          # Build and execute a native example; expects 42
make native-if-also
make native-functions
make native-callables
build/flecha build examples/callback_algorithms.fl --lib std=std/src \
    -o build/callback-algorithms
make native-while
make native-loop-control
make native-casts
make native-string-view
make native-owning-string
make native-stdout
make native-definite-assignment
```

Test builds use `build-tests` by default. The sanitizer build uses `build-sanitizers`. These locations can be overridden:

```sh
make BUILD_DIR=out TEST_BUILD_DIR=out-tests build
```

If GoogleTest is already available locally, pass its source directory to the sanitizer target with `GTEST_SOURCE_DIR=/path/to/googletest`.

## Repository layout

```text
src/                    Compiler, runtime, standard library, and tests
std/                    Flecha standard-library source packages
examples/               Small language and package examples
docs/                   Feature, implementation, and design documentation
editors/neovim/         Neovim filetype and syntax support
editors/vscode/         Visual Studio Code syntax and language-client extension
SPEC.md                 Current language specification draft
CODE_STYLE.md           C++ and repository style guidance
CMakeLists.txt          CMake build definition
Makefile                Convenient build, test, and example targets
```

## Documentation guide

- [`docs/vision.md`](docs/vision.md) — the direction toward a self-hosted,
  performant Flecha 1.0 and the possibilities beyond it
- [`CHANGELOG.md`](CHANGELOG.md) — release notes and upgrade-relevant changes
- [`SPEC.md`](SPEC.md) — language goals, syntax, types, and current specification draft
- [`docs/compiler.md`](docs/compiler.md) — compiler commands, outputs, and installed layout
- [`docs/longbow.md`](docs/longbow.md) — project manifests, commands, and local dependencies
- [`docs/sandbox.md`](docs/sandbox.md) — disposable Docker development environment
- [`docs/editors.md`](docs/editors.md) — VS Code and Neovim installation and packaging
- [`docs/release_0_1.md`](docs/release_0_1.md) — 0.1 distribution contract and release gates
- [`docs/release_0_1_1.md`](docs/release_0_1_1.md) — v0.1.1 stabilization scope and release condition
- [`docs/release_0_2.md`](docs/release_0_2.md) — v0.2.0 language and tooling design targets
- [`docs/release_0_2_1.md`](docs/release_0_2_1.md) — v0.2.1 module-correctness milestone
- [`docs/release_0_3.md`](docs/release_0_3.md) — v0.3.0 application-capable standard-library milestone
- [`docs/release_0_3_0.md`](docs/release_0_3_0.md) — v0.3.0 release notes and upgrade guide
- [`docs/release_0_3_1.md`](docs/release_0_3_1.md) — v0.3.1 JSON slice bug-fix notes
- [`docs/release_0_3_2.md`](docs/release_0_3_2.md) — v0.3.2 analyzer protocol and correctness fixes
- [`docs/release_0_3_3.md`](docs/release_0_3_3.md) — v0.3.3 Longbow development-toolchain compatibility fix
- [`docs/release_0_4_2.md`](docs/release_0_4_2.md) — v0.4.2 enum conversion and diagnostic fixes
- [`docs/release_0_4_1.md`](docs/release_0_4_1.md) — v0.4.1 analyzer diagnostics and release-tooling fixes
- [`docs/release_0_4_0.md`](docs/release_0_4_0.md) — v0.4.0 release, installation, migration, and limitations
- [`docs/distribution.md`](docs/distribution.md) — native packages, fallback installers, signing, and channel promotion
- [`docs/standard_library.md`](docs/standard_library.md) — generated public module and declaration index
- [`docs/toolchains.md`](docs/toolchains.md) — supported compiler, LLVM, linker, SDK, and CI versions
- [`docs/semantic_analysis.md`](docs/semantic_analysis.md) — name binding, types, scopes, and analysis pipeline
- [`docs/llvm_codegen.md`](docs/llvm_codegen.md) — current LLVM backend scope and limitations
- [`docs/modules.md`](docs/modules.md) — current modules, imports, and package libraries
- [`docs/decorations.md`](docs/decorations.md) — typed decoration contracts and library-defined JSON behaviors
- [`docs/interfaces-v0.4.md`](docs/interfaces-v0.4.md) — implemented v0.4
  signature-only interfaces, composition, conformance, and dispatch
- [`docs/IFG/IFG_2026_0001.txt`](docs/IFG/IFG_2026_0001.txt) — accepted v0.4
  Namespace Attachment for organizing logical modules across physical
  submodule folders
- [`docs/behaviors-v0.4.md`](docs/behaviors-v0.4.md) — accepted v0.4 typed
  decoration behaviors that derive interface implementations
- [`docs/IFG/IFG_2026_0006.txt`](docs/IFG/IFG_2026_0006.txt) — accepted v0.4
  contract and completion criteria for typed decorations and behaviors
- [`docs/IFG/IFG_2026_0007.txt`](docs/IFG/IFG_2026_0007.txt) — accepted v0.4
  scoped, single-threaded async contract and release gate
- [`docs/async-design.md`](docs/async-design.md) — async foundation guide:
  selected syntax, task execution, high-/low-level model, and open decisions
- [`docs/IFG/IFG_2026_0000.txt`](docs/IFG/IFG_2026_0000.txt) — the 2026 reader
  and process for the Idiomatic Flecha Guideline RFC series
- [`docs/module_composition.md`](docs/module_composition.md) — corrected 0.2.1 logical-module model
- [`docs/memory_safety_invariants.md`](docs/memory_safety_invariants.md) — normative safety properties and the concurrency gate
- [`docs/memory_model.md`](docs/memory_model.md) — memory model proposal and implementation status
- [`docs/ownership_contracts.md`](docs/ownership_contracts.md) — `own` and `lend` contracts
- [`docs/checked_references.md`](docs/checked_references.md) — checked reference behavior
- [`docs/ref_and_slice_returns.md`](docs/ref_and_slice_returns.md) — returned reference and slice contracts
- [`docs/dynamic_arrays.md`](docs/dynamic_arrays.md) and [`docs/fixed_arrays.md`](docs/fixed_arrays.md) — array features
- [`docs/collections.md`](docs/collections.md) — Stage 2 collection ownership,
  relocation, borrowing, and acceptance contracts
- [`docs/memory.md`](docs/memory.md) — typed slice copying, filling, swapping, and error contracts
- [`docs/math.md`](docs/math.md) — standard-library ordered math operations
- [`docs/bytes.md`](docs/bytes.md) — raw byte storage and sequence operations
- [`docs/encoding.md`](docs/encoding.md) — binary and hexadecimal encoding
- [`docs/hashing.md`](docs/hashing.md) — structural non-cryptographic hashing
- [`docs/cryptography.md`](docs/cryptography.md) — SHA-256 and SHA-512 secure hashing
- [`docs/generics.md`](docs/generics.md) — generic specialization and direct-call inference
- [`docs/os.md`](docs/os.md) — command-line arguments and environment variables
- [`docs/process.md`](docs/process.md) — child commands, pipes, and exit status
- [`docs/path.md`](docs/path.md) — lexical POSIX and Windows path operations
- [`docs/time.md`](docs/time.md) — durations, clocks, timestamps, and blocking sleep
- [`docs/network.md`](docs/network.md) — IPv4/IPv6 addresses, socket addresses, and hostname resolution
- [`docs/random.md`](docs/random.md) — secure host randomness and deterministic generation
- [`docs/testing.md`](docs/testing.md) — test assertions, diagnostics, and failure behavior
- [`docs/error_values.md`](docs/error_values.md) — error declarations and propagation
- [`docs/crashable_functions.md`](docs/crashable_functions.md) — explicit unrecoverable effects and crash reports
- [`docs/enums.md`](docs/enums.md) — nominal enums, defaults, discriminants, and member functions
- [`editors/vscode/README.md`](editors/vscode/README.md) — Visual Studio Code highlighting and language-server setup
- [`editors/neovim/README.md`](editors/neovim/README.md) — Neovim installation and usage

The documentation distinguishes implemented behavior from proposals and
current limitations. When behavior differs between a design proposal and the
compiler, the feature guide, compiler tests, and diagnostics describe the
implemented contract.

## Development

Use the existing build and test targets when possible. C++ code follows the conventions in [`CODE_STYLE.md`](CODE_STYLE.md), and generated build directories should remain uncommitted. Before opening a change, run the relevant focused tests as well as `make test` when practical.

Pull requests run unit and native tests, sanitizers, editor checks, VSIX
packaging, and cross-platform package smoke tests. Publishing a GitHub Release
with a matching semantic version tag builds and attaches the
Linux, Windows, and macOS bundles plus the Visual Studio Code extension. See the
[`distribution and release guide`](docs/distribution.md#release-order).

The working tree may contain experimental language work, so changes should preserve existing diagnostics, examples, and test fixtures unless the behavior change is intentional and documented.

## Contributing

Contributions are welcome. Please read [`CONTRIBUTING.md`](CONTRIBUTING.md)
before opening a pull request, including the project's human-authorship and
AI-assisted contribution policy. C++ changes also follow
[`CODE_STYLE.md`](CODE_STYLE.md).

## License

Flecha is distributed under the terms of [`LICENSE`](LICENSE).
