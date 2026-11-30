#!/usr/bin/env python3
"""Generate package-manager metadata from qualified release checksums."""

from __future__ import annotations

import argparse
import json
import re
import shutil
from pathlib import Path


DEFAULT_REPOSITORY = "segfaultcafe/flecha"
PACKAGE_IDENTIFIER = "Flecha.Flecha"


def parse_checksums(path: Path) -> dict[str, str]:
    checksums: dict[str, str] = {}
    for line_number, raw_line in enumerate(path.read_text().splitlines(), 1):
        line = raw_line.strip()
        if not line:
            continue
        match = re.fullmatch(r"([0-9a-fA-F]{64})\s+[*]?(.+)", line)
        if not match:
            raise ValueError(f"{path}:{line_number}: invalid SHA256SUMS entry")
        digest, name = match.groups()
        name = Path(name).name
        if name in checksums:
            raise ValueError(f"{path}:{line_number}: duplicate checksum for {name}")
        checksums[name] = digest.lower()
    return checksums


def required_assets(version: str) -> dict[str, str]:
    stem = f"flecha-{version}"
    return {
        "linux_archive": f"{stem}-linux-x86_64.tar.gz",
        "linux_deb": f"{stem}-linux-x86_64.deb",
        "macos_x86_64": f"{stem}-macos-x86_64.tar.gz",
        "macos_arm64": f"{stem}-macos-arm64.tar.gz",
        "windows_archive": f"{stem}-windows-x86_64.zip",
        "windows_installer": f"{stem}-windows-x86_64.exe",
    }


def release_url(repository: str, version: str, asset: str) -> str:
    return f"https://github.com/{repository}/releases/download/v{version}/{asset}"


def render_homebrew(
    version: str, repository: str, assets: dict[str, str], sums: dict[str, str]
) -> str:
    url = lambda key: release_url(repository, version, assets[key])
    return f'''class Flecha < Formula
  desc "Flecha programming language, toolchain, and language server"
  homepage "https://github.com/{repository}"
  version "{version}"
  license "MIT"

  on_macos do
    if Hardware::CPU.arm?
      url "{url("macos_arm64")}"
      sha256 "{sums[assets["macos_arm64"]]}"
    else
      url "{url("macos_x86_64")}"
      sha256 "{sums[assets["macos_x86_64"]]}"
    end
  end

  on_linux do
    url "{url("linux_archive")}"
    sha256 "{sums[assets["linux_archive"]]}"
    depends_on "llvm"
  end

  def install
    prefix.install Dir["*"]
  end

  test do
    assert_match version.to_s, shell_output("#{{bin}}/flecha --version")
  end
end
'''


def render_winget(
    version: str, repository: str, assets: dict[str, str], sums: dict[str, str]
) -> dict[str, str]:
    installer = assets["windows_installer"]
    version_manifest = f'''PackageIdentifier: {PACKAGE_IDENTIFIER}
PackageVersion: {version}
DefaultLocale: en-US
ManifestType: version
ManifestVersion: 1.9.0
'''
    installer_manifest = f'''PackageIdentifier: {PACKAGE_IDENTIFIER}
PackageVersion: {version}
InstallerType: nullsoft
Scope: machine
InstallModes:
  - interactive
  - silent
  - silentWithProgress
UpgradeBehavior: install
Installers:
  - Architecture: x64
    InstallerUrl: {release_url(repository, version, installer)}
    InstallerSha256: {sums[installer].upper()}
ManifestType: installer
ManifestVersion: 1.9.0
'''
    locale_manifest = f'''PackageIdentifier: {PACKAGE_IDENTIFIER}
PackageVersion: {version}
PackageLocale: en-US
Publisher: Flecha
PublisherUrl: https://github.com/{repository}
PackageName: Flecha
PackageUrl: https://github.com/{repository}
License: MIT
LicenseUrl: https://github.com/{repository}/blob/v{version}/LICENSE
ShortDescription: Flecha programming language, toolchain, and language server
ManifestType: defaultLocale
ManifestVersion: 1.9.0
'''
    prefix = f"{PACKAGE_IDENTIFIER}.yaml"
    return {
        prefix: version_manifest,
        f"{PACKAGE_IDENTIFIER}.installer.yaml": installer_manifest,
        f"{PACKAGE_IDENTIFIER}.locale.en-US.yaml": locale_manifest,
    }


def render_aur(
    version: str, repository: str, assets: dict[str, str], sums: dict[str, str]
) -> str:
    asset = assets["linux_archive"]
    return f'''# Maintainer: Flecha maintainers
pkgname=flecha-bin
pkgver={version}
pkgrel=1
pkgdesc='Flecha programming language, toolchain, and language server'
arch=('x86_64')
url='https://github.com/{repository}'
license=('MIT')
depends=('clang' 'binutils' 'glibc')
provides=('flecha')
conflicts=('flecha')
source=('flecha-{version}.tar.gz::{release_url(repository, version, asset)}')
sha256sums=('{sums[asset]}')

package() {{
  local bundle="$srcdir/flecha-${{pkgver}}-linux-x86_64"
  install -d "$pkgdir/opt/flecha" "$pkgdir/usr/bin"
  cp -a "$bundle/bin" "$bundle/lib" "$bundle/share" "$pkgdir/opt/flecha/"
  for tool in flecha longbow flecha-lsp; do
    ln -s "/opt/flecha/bin/$tool" "$pkgdir/usr/bin/$tool"
  done
}}
'''


def render_msys2(
    version: str, repository: str, assets: dict[str, str], sums: dict[str, str]
) -> str:
    asset = assets["windows_archive"]
    return f'''_realname=flecha
pkgbase=mingw-w64-${{_realname}}
pkgname="${{MINGW_PACKAGE_PREFIX}}-${{_realname}}"
pkgver={version}
pkgrel=1
pkgdesc='Flecha programming language, toolchain, and language server (mingw-w64)'
arch=('any')
mingw_arch=('ucrt64')
url='https://github.com/{repository}'
license=('MIT')
depends=("${{MINGW_PACKAGE_PREFIX}}-clang")
provides=("${{MINGW_PACKAGE_PREFIX}}-flecha")
source=('flecha-{version}.zip::{release_url(repository, version, asset)}')
sha256sums=('{sums[asset]}')

package() {{
  local bundle="$srcdir/flecha-${{pkgver}}-windows-x86_64"
  install -d "$pkgdir${{MINGW_PREFIX}}"
  cp -a "$bundle/bin" "$bundle/lib" "$bundle/share" "$pkgdir${{MINGW_PREFIX}}/"
}}
'''


def render_apt_source(repository: str) -> str:
    owner = repository.split("/", 1)[0]
    base = f"https://{owner}.github.io/flecha-apt"
    return f'''Types: deb
URIs: {base}
Suites: stable
Components: main
Architectures: amd64
Signed-By: /etc/apt/keyrings/flecha.gpg
'''


def generate(version: str, repository: str, checksum_file: Path, output: Path) -> None:
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise ValueError("version must use X.Y.Z")
    if not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repository):
        raise ValueError("repository must use owner/name")

    sums = parse_checksums(checksum_file)
    assets = required_assets(version)
    missing = sorted(name for name in assets.values() if name not in sums)
    if missing:
        raise ValueError("missing checksums: " + ", ".join(missing))

    if output.exists():
        shutil.rmtree(output)
    (output / "homebrew" / "Formula").mkdir(parents=True)
    (output / "winget").mkdir(parents=True)
    (output / "aur").mkdir(parents=True)
    (output / "msys2").mkdir(parents=True)
    (output / "apt").mkdir(parents=True)

    (output / "homebrew" / "Formula" / "flecha.rb").write_text(
        render_homebrew(version, repository, assets, sums)
    )
    for name, contents in render_winget(version, repository, assets, sums).items():
        (output / "winget" / name).write_text(contents)
    (output / "aur" / "PKGBUILD").write_text(
        render_aur(version, repository, assets, sums)
    )
    (output / "msys2" / "PKGBUILD").write_text(
        render_msys2(version, repository, assets, sums)
    )
    (output / "apt" / "flecha.sources").write_text(render_apt_source(repository))
    (output / "release-assets.json").write_text(
        json.dumps(
            {
                "version": version,
                "repository": repository,
                "assets": {
                    key: {"name": name, "sha256": sums[name]}
                    for key, name in assets.items()
                },
            },
            indent=2,
            sort_keys=True,
        )
        + "\n"
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", required=True)
    parser.add_argument("--repository", default=DEFAULT_REPOSITORY)
    parser.add_argument("--checksums", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        generate(args.version, args.repository, args.checksums, args.output)
    except ValueError as error:
        parser.error(str(error))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
