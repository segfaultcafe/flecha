# Flecha 0.4.2 release and upgrade notes

Flecha 0.4.2 is a focused compiler-correctness patch for the 0.4 toolchain. It
preserves the runtime ABI, standard-library API, package format, and supported
target matrix from 0.4.1. The compiler, Longbow, runtime, standard library,
`flecha-lsp`, and editor clients remain one coordinated release.

## Fixed

### Enum conversions to their backing type

An enum value can now be converted explicitly to the enum's declared integer
backing type with either supported cast syntax:

```flecha
enum InspectorTag : u32 { message = 7 }

u32 first = InspectorTag::message.cast<u32>;
u32 second = InspectorTag::message as u32;
```

The default enum backing type is `u32`, so the same conversions work for enums
that omit an explicit backing declaration. The conversion preserves the enum's
integer representation and enables enum members to be used as typed constants
for application metadata and native integration.

The rule is deliberately exact. Flecha still rejects implicit enum-to-integer
conversion, conversion to a different integer width or signedness, conversion
to floating-point types, and integer-to-enum casts.

### Source-level variant diagnostics

Missing enum and error variant diagnostics no longer expose internal logical
module prefixes such as `$m2$`. The analyzer now reports the source-level type
and variant names while retaining the same exhaustiveness and lookup checks.

## Compatibility and upgrading

Projects that already build with 0.4.1 require no source or manifest changes.
Existing `>=0.4.0, <0.5.0` Flecha requirements accept 0.4.2, and existing
Longbow locks remain valid. Code that previously duplicated an enum value in a
separate integer constant can opt into the new explicit conversion.

Update the compiler, Longbow, language server, runtime, standard library, and
editor integration together so every component reports the same release. The
0.4.0 migration guidance and known limitations still apply, and Windows
artifacts remain unsigned but carry SHA-256 checksums and GitHub
build-provenance attestations.

## Installing 0.4.2

Download the archive or native package for your platform from the
[Flecha v0.4.2 release](https://github.com/segfaultcafe/flecha/releases/tag/v0.4.2),
then verify the matching entry in `SHA256SUMS` before installation.

On Debian and Ubuntu:

```sh
sudo apt install ./flecha-0.4.2-linux-x86_64.deb
```

On Linux and macOS, the fallback installer downloads and verifies the matching
portable archive:

```sh
curl --proto '=https' --tlsv1.2 -fsSLO \
  https://github.com/segfaultcafe/flecha/releases/download/v0.4.2/install.sh
sh install.sh
```

On Windows, run `flecha-0.4.2-windows-x86_64.exe` or use the PowerShell
installer from the release. Verify unsigned Windows assets before running them:

```sh
gh attestation verify flecha-0.4.2-windows-x86_64.exe \
  --repo segfaultcafe/flecha
```

## Verifying the coordinated toolchain

Start a new terminal after upgrading and check the installed tools:

```sh
flecha --version
longbow --version
```

Both commands must report `0.4.2`. The release workflow separately checks
native compilation, Longbow package operations, the bundled language-server
handshake, the runtime, relocated installs, editor packaging, checksums, and
platform archives before publication.
