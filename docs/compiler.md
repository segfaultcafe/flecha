# Flecha compiler

`flecha` is the language compiler shipped in Flecha release archives. It
loads a `.fl` entry module and its imports, performs semantic and ownership
checks, lowers the program, and can emit LLVM IR, a native object, or a native
executable for the host platform.

## Commands

```text
flecha <-h|--help>
flecha help [COMMAND]
flecha --version
flecha check INPUT [--root DIR] [--lib NAME=DIR ...]
                   [--package-graph GRAPH]
flecha build INPUT -o OUTPUT [--root DIR] [--lib NAME=DIR ...]
             [--package-graph GRAPH]
             [--link OBJECT-OR-LIBRARY ...]
flecha test INPUT_TEST [--root DIR] [--lib NAME=DIR ...] [--verbose]
            [--package-graph GRAPH]
            [--link OBJECT-OR-LIBRARY ...]
flecha --emit-llvm INPUT [-o OUTPUT] [--root DIR] [--lib NAME=DIR ...]
                         [--package-graph GRAPH]
flecha --emit-object INPUT -o OUTPUT [--root DIR] [--lib NAME=DIR ...]
                                      [--package-graph GRAPH]
```

`flecha --help`, `flecha -h`, and `flecha help` print the global command list
to standard output and exit successfully. `flecha help COMMAND`,
`flecha COMMAND --help`, and `flecha COMMAND -h` print focused usage for that
command without reading an input file. Invalid invocations continue to print
compact usage to standard error and return a nonzero status.

Release builds report the package version, such as `flecha 0.1.1`. Builds from
a Git checkout append the number of commits since the matching release tag and
the abbreviated commit, such as `flecha 0.1.1-5-g3738687`; tracked local edits
also append `-dirty`. A shallow checkout without the release tag uses
`0.1.1-dev-g<commit>`. Set the CMake cache variable `FLECHA_BUILD_VERSION` to
provide an explicit value when Git metadata is unavailable. Official release
jobs configure with `FLECHA_RELEASE_BUILD=ON`, which always reports exactly the
package version and never includes a Git or dirty-worktree suffix.

`check` runs the complete frontend without creating an artifact. `build` emits
and links a host-native executable with the Flecha runtime. `test` requires an
entry source unit declaring a logical `<name>_test` module, loads every source
unit contributing to that module, builds a temporary native runner, executes
the test declarations from the requested source file, and returns a nonzero
status when any selected test records a failure. Test filenames are arbitrary.
Its default output is one dot-leader status line for the requested file;
`--verbose` instead shows one status line per selected test. Assertion failures retain
their detailed `testing::UnitTest` output beneath the failed test and include
the test declaration's `file:line:column` location. This location identifies
the test function, not an inferred defect inside the production function.
Both modes report the number of passed and failed tests. `--emit-object` stops
before final executable linking. When the loaded sources contain embedded
`foreign c` or `foreign asm` blocks, their temporary objects are relocatably
merged into the emitted object.
`--emit-llvm` writes textual LLVM IR, or prints it when `-o` is omitted.

The `inline` and `noinline` function modifiers are optimization contracts.
Native lowering marks deliberately small `inline` hot-path wrappers
`alwaysinline`, while `noinline` keeps a large or cold body out of its caller.
They do not change typing, ownership, errors, visibility, or runtime behavior;
correctness must never depend on a backend transformation. The modifiers are
mutually exclusive by contract. Flecha's collection implementation uses them
to expose a capacity-proven reserved `Array::push` store while retaining the
complete fallible growth path as a cold call.

`--root` supplies the source root used by `root::` imports. Each `--lib`
option maps one `lib::` namespace to a source directory. `--link` adds a native
object or library when building or testing code containing `extern`
declarations.

Longbow uses `--package-graph` to supply the versioned resolved graph described
in [the package ecosystem](package_ecosystem.md). Within that graph,
`lib::<alias>` is resolved through the dependency map of the package containing
the importing source, while `root` remains that package's own source root. The
graph option cannot be combined with `--root` or `--lib`. Direct compiler users
may continue using those legacy options for a flat set of local libraries.

The compiler invokes a host C++ linker driver for executable builds. Release
packages validate this path on Linux, Windows, and macOS.
Set `FLECHA_LINKER` to a driver name or full path to override automatic
discovery. A configured override is authoritative and does not fall back to
another driver.

### Binary release requirements

Release archives include the matching LLVM shared runtime, so using an archive
does not require LLVM development files. Emitting and linking an executable
does require a host C++ linker driver and the platform's native SDK components:

- Linux requires `clang++`, `g++`, or `c++`, together with the system C/C++
  development and startup files. The release smoke test installs `binutils`,
  `clang-18`, and `libc6-dev` on Ubuntu 24.04.
- Windows packages target MSYS2 UCRT64 and require its `clang++` driver on
  `PATH`. The release smoke test installs `mingw-w64-ucrt-x86_64-clang`; it does
  not install the LLVM development package.
- macOS requires the Xcode command-line tools, including `clang++` and the
  macOS SDK. Install them with `xcode-select --install` when they are absent.

`flecha check` does not invoke native tools. `flecha --emit-object` ordinarily
uses LLVM directly; programs containing embedded foreign blocks additionally
invoke the configured native driver to compile and relocatably merge those
blocks.
Building Flecha itself from source still requires the LLVM development package
listed in the repository build requirements. The exact supported ranges,
platform packages, and release baselines are maintained in
[`toolchains.md`](toolchains.md).

### Source-build LLVM requirement

Flecha supports LLVM 17 through 23. CMake reports the detected version and
rejects missing, incomplete, older, or newer LLVM installations before
compilation. When LLVM is installed outside the default search path, configure
with its CMake package directory:

```sh
cmake -S . -B build -G Ninja \
    -DLLVM_DIR="$(llvm-config --cmakedir)"
```

On macOS with Homebrew, use the `lib/cmake/llvm` directory below the selected
`llvm` formula prefix. On Windows, use the corresponding directory in the
MSYS2 UCRT64 LLVM installation.

## Installed layout

The compiler locates its version-matched runtime archive relative to the
installed executable. `FLECHA_RUNTIME_LIBRARY` can override that path for
development and diagnostics. Moving a complete Flecha installation or
unpacked release archive must preserve the relative `bin` and `lib` layout.

Most users should use [Longbow](longbow.md), which supplies the project root,
dependencies, output paths, and native link inputs from `longbow.toml`.
