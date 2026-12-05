# Flecha 0.4.1 release and upgrade notes

Flecha 0.4.1 is a focused correctness and release-tooling patch for the 0.4
toolchain. It preserves the language, runtime ABI, standard-library API,
package format, and supported target matrix from 0.4.0. The compiler, Longbow,
runtime, standard library, `flecha-lsp`, and editor clients remain one
coordinated release.

## Fixed

### Source-level duplicate diagnostics

Duplicate declarations in logical modules can carry internal names such as
`$m2$Record::init` while the analyzer assembles declarations from several
source files. Flecha 0.4.1 removes that implementation prefix before reporting
duplicate declarations and overloads. Diagnostics now name the declaration as
it appears in source, for example `Record::init`, without changing name
resolution or overload selection.

### Visual Studio Marketplace publication

The release automation now invokes the final OIDC-capable Visual Studio
Marketplace publishing contract with a pinned `@vscode/vsce` version. It
publishes the same versioned VSIX that the release workflow builds, verifies,
checksums, and attaches to the GitHub release. The GitHub asset remains
available even if Marketplace propagation is delayed.

## Compatibility and upgrading

Projects that already build with 0.4.0 require no source or manifest changes.
Existing `>=0.4.0, <0.5.0` Flecha requirements accept 0.4.1, and 0.4.0 Longbow
locks remain valid. Update the compiler, Longbow, language server, runtime,
standard library, and editor integration together so every component reports
the same release.

The 0.4.0 migration guidance and known limitations still apply. In particular,
compiler-derived JSON remains replaced by library behaviors, async execution
remains scoped and single-threaded, and Windows artifacts remain unsigned but
carry SHA-256 checksums and GitHub build-provenance attestations.

## Installing 0.4.1

Download the archive or native package for your platform from the
[Flecha v0.4.1 release](https://github.com/segfaultcafe/flecha/releases/tag/v0.4.1),
then verify the matching entry in `SHA256SUMS` before installation.

On Debian and Ubuntu:

```sh
sudo apt install ./flecha-0.4.1-linux-x86_64.deb
```

On Linux and macOS, the fallback installer downloads and verifies the matching
portable archive:

```sh
curl --proto '=https' --tlsv1.2 -fsSLO \
  https://github.com/segfaultcafe/flecha/releases/download/v0.4.1/install.sh
sh install.sh
```

On Windows, run `flecha-0.4.1-windows-x86_64.exe` or use the PowerShell
installer from the release. Verify unsigned Windows assets before running them:

```sh
gh attestation verify flecha-0.4.1-windows-x86_64.exe \
  --repo segfaultcafe/flecha
```

## Verifying the coordinated toolchain

Start a new terminal after upgrading and check the installed tools:

```sh
flecha --version
longbow --version
```

Both commands must report `0.4.1`. The release workflow separately checks native
compilation, Longbow package operations, the bundled language-server handshake,
the runtime, relocated installs, editor packaging, checksums, and platform
archives before publication.
