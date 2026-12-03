"""Verify that local link checks have the same inputs before and after a build."""

from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from verify_references import check_local_links


class ReferenceLinkTests(unittest.TestCase):
    def test_build_outputs_do_not_change_source_link_checks(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve() / "build-checkout"
            guide = root / "docs/building.md"
            guide.parent.mkdir(parents=True)
            guide.write_text("[Overview](../README.md)", encoding="utf-8")
            readme = root / "README.md"
            readme.write_text("[Build guide](docs/building.md)", encoding="utf-8")
            self.assertEqual(check_local_links(root), (2, 2, []))

            for directory in ("build", "examples/basic/build-release", "examples/managed_components",
                              ".git", ".pio", "hil_logs"):
                artifact = root / directory / "output.md"
                artifact.parent.mkdir(parents=True)
                artifact.write_text("[Generated link](absent.txt)", encoding="utf-8")
            self.assertEqual(check_local_links(root), (2, 2, []))

            readme.write_text("[Firmware](examples/basic/build-release/output.md)\n"
                              "[Output directory](build/)\n[Guide](docs/missing.md)", encoding="utf-8")
            docs, links, errors = check_local_links(root)
            self.assertEqual((docs, links), (2, 4))
            self.assertEqual(errors, [
                "README.md: link to workspace output: examples/basic/build-release/output.md",
                "README.md: link to workspace output: build/",
                "README.md: missing local link: docs/missing.md",
            ])


if __name__ == "__main__":
    unittest.main()
