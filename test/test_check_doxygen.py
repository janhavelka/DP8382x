"""Exercise the documentation checker without requiring a Doxygen installation."""

from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
from xml.etree import ElementTree as ET

from tools import check_doxygen as checker
from tools.package_process import run_command


class GeneratedDocumentationTests(unittest.TestCase):
    """Use a small XML index and its corresponding rendered files."""

    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.html = self.root / "html"
        self.xml = self.root / "xml"
        self.html.mkdir()
        self.xml.mkdir()
        self.index = ET.Element("doxygenindex")
        self.compound("sample", "struct", "Sample", """
            <sectiondef>
              <memberdef id="sample_1aState" prot="public">
                <name>state</name><briefdescription>Selected state.</briefdescription>
                <enumvalue id="sample_1aStateReady">
                  <name>READY</name><briefdescription>Available.</briefdescription>
                </enumvalue>
              </memberdef>
              <memberdef id="sample_1aInternal" prot="private"><name>_internal</name></memberdef>
            </sectiondef>""")
        self.compound("hidden", "class", "Sample::Hidden", "", prot="private")
        self.sample_html = '<a id="aState"></a><a id="aStateReady"></a>'
        (self.html / "sample.html").write_text(self.sample_html, encoding="utf-8")
        (self.html / "index.html").write_text(
            '<a href="sample.html#aState">Sample</a><script src="api.js"></script>', encoding="utf-8"
        )
        (self.html / "api.js").touch()
        self.assertEqual(self.errors(), set())

    def compound(self, refid, kind, name, contents, *, prot="public"):
        ET.SubElement(self.index, "compound", refid=refid, kind=kind)
        ET.ElementTree(self.index).write(self.xml / "index.xml", encoding="utf-8")
        (self.xml / f"{refid}.xml").write_text(
            f'<doxygen><compounddef kind="{kind}" prot="{prot}"><compoundname>{name}</compoundname>'
            f'<briefdescription>{name} contract.</briefdescription>{contents}</compounddef></doxygen>',
            encoding="utf-8",
        )

    def errors(self):
        pages, errors = checker.check_html(self.html)
        with patch.object(checker, "ROOT", self.root), patch.object(checker, "REQUIRED_TYPES", {"Sample"}):
            return errors | checker.check_api(self.root, pages)

    def test_missing_public_page(self):
        (self.html / "sample.html").unlink()
        self.assertIn("Public API page missing: Sample", self.errors())

    def test_public_union_requires_page(self):
        self.compound("payload", "union", "Payload", "")
        self.assertEqual(self.errors(), {"Public API page missing: Payload"})

    def test_missing_linked_anchor_and_asset(self):
        (self.html / "sample.html").write_text('<a id="aStateReady"></a>', encoding="utf-8")
        (self.html / "api.js").unlink()
        self.assertEqual(self.errors(), {
            "Missing local anchor: index.html: sample.html#aState",
            "Missing local document or asset: index.html: api.js",
            "Public member missing in HTML: state",
        })

    def test_unlinked_enum_value_still_requires_anchor(self):
        (self.html / "sample.html").write_text('<a id="aState"></a>', encoding="utf-8")
        self.assertEqual(self.errors(), {"Public enum value missing in HTML: state::READY"})

    def test_private_exposure(self):
        (self.html / "hidden.html").touch()
        (self.html / "sample.html").write_text(
            self.sample_html + '<a id="aInternal"></a>', encoding="utf-8"
        )
        self.assertEqual(self.errors(), {
            "Private type exposed in HTML: Sample::Hidden", "Private member exposed in HTML: _internal",
        })

    def test_vendor_input(self):
        self.compound("vendor", "file", "vendor.h", '<location file="docs/reference/vendor.h"/>')
        (self.html / "vendor.html").touch()
        self.assertEqual(self.errors(), {"Unexpected implementation, vendor or build input: docs/reference/vendor.h"})


class GenerationTests(unittest.TestCase):
    def failed_generator(self, script, expected, *, timeout=30):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            (root / "Doxyfile").write_text("PROJECT_NAME = sample\n", encoding="utf-8")
            previous = root / "build" / "doxygen" / "html" / "index.html"
            previous.parent.mkdir(parents=True)
            previous.write_text("previous generation", encoding="utf-8")
            sandbox = root / "temporary"
            sandbox.mkdir()
            marker = sandbox / "outside-checker"
            marker.touch()

            def launch(label, command, cwd, **options):
                # Substitute a controllable generator. Exercise the checker's real
                # timeout, exit validation and TemporaryDirectory lifetime.
                config = Path(command[1])
                self.assertEqual(config.parent.parent, sandbox)
                partial = config.parent / "generated"
                self.assertIn(f'OUTPUT_DIRECTORY = "{partial.as_posix()}"', config.read_text(encoding="utf-8"))
                partial.mkdir()
                (partial / "incomplete").touch()
                return run_command(label, [sys.executable, "-BIS", "-c", script], cwd, **options)

            with (patch.object(checker, "ROOT", root),
                  patch.object(checker.shutil, "which", return_value="fixture-generator"),
                  patch.object(tempfile, "tempdir", str(sandbox)),
                  patch.object(checker, "TIMEOUT_SECONDS", timeout),
                  patch.object(checker, "run_command", side_effect=launch),
                  self.assertRaisesRegex(ValueError, expected)):
                checker.main()
            self.assertEqual(list(sandbox.iterdir()), [marker])
            self.assertEqual(previous.read_text(encoding="utf-8"), "previous generation")

    def test_failed_generation_and_cleanup(self):
        self.failed_generator("import sys; sys.exit(7)", "Doxygen exited 7")

    def test_generation_timeout_and_cleanup(self):
        self.failed_generator("import time; time.sleep(60)", "Doxygen timed out after 2 seconds", timeout=2)
