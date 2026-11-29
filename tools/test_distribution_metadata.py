import tempfile
import unittest
from pathlib import Path

from generate_distribution_metadata import generate, required_assets


class DistributionMetadataTests(unittest.TestCase):
    def setUp(self):
        self.temporary_directory = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary_directory.name)
        self.checksums = self.root / "SHA256SUMS"
        entries = []
        for index, asset in enumerate(required_assets("0.4.0").values(), 1):
            entries.append(f"{index:064x}  {asset}")
        self.checksums.write_text("\n".join(entries) + "\n")

    def tearDown(self):
        self.temporary_directory.cleanup()

    def test_generates_all_launch_channels_from_release_assets(self):
        output = self.root / "generated"
        generate("0.4.0", "segfaultcafe/flecha", self.checksums, output)

        expected = {
            "homebrew/Formula/flecha.rb",
            "winget/Flecha.Flecha.yaml",
            "winget/Flecha.Flecha.installer.yaml",
            "winget/Flecha.Flecha.locale.en-US.yaml",
            "aur/PKGBUILD",
            "msys2/PKGBUILD",
            "apt/flecha.sources",
            "release-assets.json",
        }
        actual = {
            path.relative_to(output).as_posix()
            for path in output.rglob("*")
            if path.is_file()
        }
        self.assertEqual(expected, actual)
        combined = ""
        for path in output.rglob("*"):
            if path.is_file():
                contents = path.read_text()
                combined += contents
                self.assertNotIn("@VERSION@", contents)
        self.assertIn("0.4.0", combined)

        formula = (output / "homebrew" / "Formula" / "flecha.rb").read_text()
        self.assertIn('prefix.install Dir["*"]', formula)
        self.assertNotIn("install_symlink", formula)
        winget = (output / "winget" / "Flecha.Flecha.installer.yaml").read_text()
        self.assertIn("InstallerType: nullsoft", winget)
        self.assertIn("Architecture: x64", winget)
        aur = (output / "aur" / "PKGBUILD").read_text()
        self.assertIn('flecha-${pkgver}-linux-x86_64', aur)
        msys2 = (output / "msys2" / "PKGBUILD").read_text()
        self.assertIn("mingw_arch=('ucrt64')", msys2)
        self.assertIn('flecha-${pkgver}-windows-x86_64', msys2)

    def test_rejects_incomplete_checksums(self):
        self.checksums.write_text(
            "a" * 64 + "  flecha-0.4.0-linux-x86_64.tar.gz\n"
        )
        with self.assertRaisesRegex(ValueError, "missing checksums"):
            generate("0.4.0", "segfaultcafe/flecha", self.checksums, self.root / "out")

    def test_rejects_invalid_checksum_lines(self):
        self.checksums.write_text("not-a-checksum\n")
        with self.assertRaisesRegex(ValueError, "invalid SHA256SUMS entry"):
            generate("0.4.0", "segfaultcafe/flecha", self.checksums, self.root / "out")


if __name__ == "__main__":
    unittest.main()
