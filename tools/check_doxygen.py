#!/usr/bin/env python3
"""Check actual generated public API documentation using Doxygen and stdlib only.

Run from any directory: python tools/check_doxygen.py
Doxygen must be on PATH. Each invocation has a 120-second timeout and retains
up to 64 KiB of diagnostics. Generated HTML/XML and negative source
fixtures live in an automatically removed temporary directory. The checker
verifies public API coverage, warnings and local links offline.
"""

import argparse
from html.parser import HTMLParser
from pathlib import Path
import shutil
import sys
import tempfile
from urllib.parse import unquote, urlsplit
import xml.etree.ElementTree as ET

if __package__:
    from .package_process import run_command
else:
    from package_process import run_command


ROOT = Path(__file__).resolve().parents[1]
TIMEOUT_SECONDS = 120
DIAGNOSTIC_LIMIT = 64 * 1024
REQUIRED_TYPES = {"DP8382x::Status", "DP8382x::Config", "DP8382x::LinkSettings",
                  "DP8382x::MdioFrame", "DP8382x::MdioBatch", "DP8382x::BatchResult",
                  "DP8382x::Transport", "DP8382x::DP8382x",
                  "DP8382x::TransportSnapshot", "DP8382x::HealthSnapshot", "DP8382x::DeviceIdentity",
                  "DP8382x::Capabilities", "DP8382x::OperationToken",
                  "DP8382x::OperationBudget", "DP8382x::OperationResult", "DP8382x::OperationResultOutputs",
                  "DP8382x::OperationSnapshot", "DP8382x::StrapEvidence",
                  "DP8382x::SettingsSnapshot", "DP8382x::ConfigureOptions",
                  "DP8382x::NextPage", "DP8382x::NextPageResult", "DP8382x::LinkSnapshot",
                  "DP8382x::EvidenceSample", "DP8382x::EvidenceSnapshot", "DP8382x::CounterSnapshot",
                  "DP8382x::CableControls", "DP8382x::CableSettings", "DP8382x::CableWord",
                  "DP8382x::CableSample", "DP8382x::CableResult", "DP8382x::CableSnapshot",
                  "DP8382x::CableDiagnosis", "DP8382x::CableAutorunOptions",
                  "DP8382x::CableAutorunSnapshot", "DP8382x::InterruptSettings",
                  "DP8382x::InterruptSnapshot", "DP8382x::InterruptServiceBudget",
                  "DP8382x::InterruptServiceSnapshot", "DP8382x::Dp83822CableSnapshot",
                  "DP8382x::FiberRefreshSnapshot", "DP8382x::cmd::EeeRegister",
                  "DP8382x::EspIdf::Phy", "DP8382x::EspIdf::PhyConfig",
                  "DP8382x::EspIdf::PhyHandle", "DP8382x::EspIdf::NativeStatus"}


class HtmlPage(HTMLParser):
    """Collect generated local references and named anchors without fetching URLs."""

    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.links = []
        self.anchors = set()

    def handle_starttag(self, tag, attrs):
        values = dict(attrs)
        for name in ("href", "src"):
            if values.get(name):
                self.links.append(values[name])
        if values.get("id"):
            self.anchors.add(values["id"])
        if tag == "a" and values.get("name"):
            self.anchors.add(values["name"])


def check_html(html):
    """Require existing generated targets and HTML anchors within the output tree."""
    pages = {}
    for path in html.rglob("*.html"):
        page = HtmlPage()
        page.feed(path.read_text(encoding="utf-8"))
        pages[path.resolve()] = page
    errors = set()
    if (html / "index.html") not in pages:
        errors.add("Missing HTML landing page")
    for path, page in pages.items():
        for link in page.links:
            url = urlsplit(link)
            if url.scheme or url.netloc:
                continue
            target = (path.parent / unquote(url.path)).resolve() if url.path else path
            label = f"{path.relative_to(html)}: {link}"
            if not target.is_relative_to(html) or not target.is_file():
                errors.add(f"Missing local document or asset: {label}")
            elif (url.fragment and target in pages and
                  unquote(url.fragment) not in pages[target].anchors):
                errors.add(f"Missing local anchor: {label}")
    return pages, errors


def has_documentation(element):
    """Test source-derived descriptions, independently of page extraction."""
    return any("".join(element.itertext()).strip()
               for element in element.findall("briefdescription") +
               element.findall("detaileddescription"))


def rendered(element, html, pages):
    """Look up the anchor on its defining page, including scoped enum values."""
    owner, anchor = element.attrib["id"].rsplit("_1", 1)
    page = pages.get(html / f"{owner}.html")
    return page is not None and anchor in page.anchors


def check_api(output, pages):
    """Require header/type pages, public comments, and rendered member anchors."""
    html = output / "html"
    xml = output / "xml"
    errors = set()
    files = set()
    public_types = set()
    for entry in ET.parse(xml / "index.xml").getroot().findall("compound"):
        refid = entry.attrib["refid"]
        compound = ET.parse(xml / f"{refid}.xml").getroot().find("compounddef")
        name = compound.findtext("compoundname")
        kind = compound.get("kind")
        path = html / f"{refid}.html"
        if kind == "file":
            files.add(compound.find("location").attrib["file"].replace("\\", "/"))
        if compound.get("prot") == "private":
            if path in pages:
                errors.add(f"Private type exposed in HTML: {name}")
            continue
        if kind not in {"file", "class", "struct", "union", "namespace"}:
            continue
        if kind in {"class", "struct", "union"}:
            public_types.add(name)
        if path not in pages:
            errors.add(f"Public API page missing: {name}")
        if kind != "namespace" and not has_documentation(compound):
            errors.add(f"Missing public documentation: {name}")
        for member in compound.findall("sectiondef/memberdef"):
            member_name = member.findtext("qualifiedname") or member.findtext("name")
            # XML can contain private members even when HTML extraction omits them.
            visible = rendered(member, html, pages)
            if member.get("prot") == "private":
                if visible:
                    errors.add(f"Private member exposed in HTML: {member_name}")
                continue
            if not has_documentation(member):
                errors.add(f"Missing public documentation: {member_name}")
            if not visible:
                errors.add(f"Public member missing in HTML: {member_name}")
            for value in member.findall("enumvalue"):
                value_name = f"{member_name}::{value.findtext('name')}"
                if not has_documentation(value):
                    errors.add(f"Missing enum-value documentation: {value_name}")
                if not rendered(value, html, pages):
                    errors.add(f"Public enum value missing in HTML: {value_name}")
    for missing in sorted(REQUIRED_TYPES - public_types):
        errors.add(f"Required public type missing: {missing}")
    headers = ROOT / "include" / "DP8382x"
    expected = {path.relative_to(ROOT).as_posix() for path in headers.rglob("*.h")
                if not {"private", "vendor", "build"}.intersection(path.relative_to(headers).parts)}
    for missing in sorted(expected - files):
        errors.add(f"Public header missing from documentation: {missing}")
    for unexpected in sorted(files - expected):
        errors.add(f"Unexpected implementation, vendor or build input: {unexpected}")
    return errors


def run_doxygen(executable, configuration, output, source=None, *, supervised=False):
    """Return diagnostics from a real generation or an expected fixture rejection."""
    configuration += (f'\nOUTPUT_DIRECTORY = "{output.as_posix()}"\n'
                      'GENERATE_XML = YES\nWARN_LOGFILE =\nWARN_AS_ERROR = YES\n')
    if source is not None:
        configuration += f'INPUT = "{source.as_posix()}"\n'
    config_path = output.parent / "Doxyfile"
    config_path.write_text(configuration, encoding="utf-8")
    messages = run_command(
        "Doxygen", [executable, str(config_path)], ROOT, timeout=TIMEOUT_SECONDS,
        output_limit=DIAGNOSTIC_LIMIT, expected_exit=1 if source is not None else 0,
        stderr_only=source is None, parent_owns_group=supervised,
    )
    return messages.decode("utf-8", errors="replace")


def check_negative_fixtures(executable, configuration, workspace, *, supervised=False):
    """Require each public-header diagnostic even under a build directory."""
    fixtures = (
        ("missing-docs", """/// @file fixture.h
/// @brief Missing-documentation rejection fixture.
namespace Fixture {
int undocumentedPublicFunction(int value);
}
""", "undocumentedPublicFunction", "not documented"),
        ("invalid-param", """/// @file fixture.h
/// @brief Invalid-parameter rejection fixture.
namespace Fixture {
/// @brief Echo a caller value.
/// @param[in] nonexistent Parameter deliberately absent from the declaration.
/// @return The caller value.
int documentedPublicFunction(int value);
}
""", "nonexistent", "not found"),
        ("missing-field", """/// @file fixture.h
/// @brief Public field rejection fixture.

/// @brief Coordinates in pixels.
struct Point {
    int undocumentedCoordinate;
};
""", "undocumentedCoordinate", "not documented"),
        ("missing-enum-value", """/// @file fixture.h
/// @brief Public enum rejection fixture.

/// @brief Requested speed.
enum class Speed {
    undocumentedSpeed
};
""", "undocumentedSpeed", "is missing"),
        ("missing-param", """/// @file fixture.h
/// @brief Partial parameter documentation rejection fixture.

/// @brief Add two offsets.
/// @param[in] first First offset in pixels.
/// @return Combined offset in pixels.
int offset(int first, int omitted);
""", "omitted", "not documented"),
    )
    for name, source, symbol, diagnostic in fixtures:
        directory = workspace / name
        # Scan a tree as in a real checkout. An exclusion matching the checkout's
        # parent would hide the fixture and produce the wrong diagnostic.
        inputs = directory / "build" / "include" / "DP8382x"
        inputs.mkdir(parents=True)
        fixture = inputs / "fixture.h"
        fixture.write_text(source, encoding="utf-8")
        messages = run_doxygen(executable, configuration, directory / "output", inputs,
                               supervised=supervised)
        if symbol not in messages or diagnostic not in messages:
            raise ValueError(f"Negative fixture {name} did not fail for the expected reason:\n{messages}")
    return len(fixtures)


def main(*, supervised=False):
    executable = shutil.which("doxygen")
    if executable is None:
        print("BLOCKED: Doxygen is required on PATH; run python tools/check_doxygen.py "
              "after installing it.", file=sys.stderr)
        return 1
    configuration = (ROOT / "Doxyfile").read_text(encoding="utf-8")
    with tempfile.TemporaryDirectory(prefix="dp8382x-doxygen-") as temporary:
        workspace = Path(temporary).resolve()
        output = workspace / "generated"
        messages = run_doxygen(executable, configuration, output, supervised=supervised)
        if messages.strip():
            print(messages, file=sys.stderr)
            return 1
        pages, errors = check_html(output / "html")
        errors.update(check_api(output, pages))
        if errors:
            print("\n".join(sorted(errors)), file=sys.stderr)
            return 1
        rejected = check_negative_fixtures(executable, configuration, workspace, supervised=supervised)
    print(f"PASS: {len(pages)} generated HTML pages; public comments/pages, local "
          f"links/assets, and {rejected} rejected negative fixtures. Temporary output removed.")
    return 0


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--supervised", action="store_true",
                        help="keep Doxygen in the POSIX process group owned by tools/package_process.py")
    args = parser.parse_args()
    try:
        raise SystemExit(main(supervised=args.supervised))
    except (OSError, ValueError, ET.ParseError) as error:
        print(f"Doxygen check failed: {error}", file=sys.stderr)
        raise SystemExit(1)
