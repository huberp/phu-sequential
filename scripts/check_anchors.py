"""Check spec and design anchors (guardrails G6.3, G6.5).

All anchors share the grammar `<KIND>-SEQ-<NN>` with `<KIND>` one of `S`, `REQ`,
`D`. Definitions:
- heading: `## S-SEQ-6: Steps`
- bullet: `- REQ-SEQ-40001: ...` (the anchor may be wrapped in backticks)
- table row whose first cell is the anchor: `| REQ-SEQ-50401 | ...`,
  `| D-SEQ-10 † | ...`

Checks:
- G6.3: a definition uses the grammar, and no legacy form (`§n`, `D-nn`,
  `REQ-n-m`, `REQ-<NAME>-nn` without the project identifier) remains.
- G1.6/G6.1: an anchor is defined at most once.
- G6.5: every anchor reference in the scanned files resolves to a definition.

Exit codes: 0 ok, 2 errors.
"""

import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent

PROJECT = "SEQ"

SCAN_GLOBS = [
    "spec/*.md",
    "docs/*.md",
    "docs/architecture/*.md",
    "docs/ui/*.md",
    "README.md",
    ".github/*.md",
    ".github/instructions/*.md",
    ".github/hooks/*.md",
    "scripts/*.tsv",
    "lib/**/*.md",
    "lib/**/*.h",
    "lib/**/*.cpp",
    "src/**/*.md",
    "src/**/*.h",
    "src/**/*.cpp",
    "tests/*.md",
    "tests/**/*.h",
    "tests/**/*.cpp",
]

ANCHOR = rf"(?:S|REQ|D)-{PROJECT}-\d+"
TOKEN_RE = re.compile(rf"(?<![A-Za-z0-9-])({ANCHOR})\b")
HEADING_DEF_RE = re.compile(rf"^#{{1,6}} `?({ANCHOR})`?: ")
BULLET_DEF_RE = re.compile(rf"^- \*{{0,2}}`?(REQ-{PROJECT}-\d+)`?\*{{0,2}}(?::| )")
TABLE_DEF_RE = re.compile(rf"^\| `?((?:REQ|D)-{PROJECT}-\d+)`?(?: [^|]*)? \|")
MALFORMED_HEADING_RE = re.compile(r"^#{1,6} `?(?:S|REQ|D)-[A-Z]+-")

LEGACY_RES = [
    re.compile(r"§"),
    re.compile(r"(?<![A-Za-z0-9-])D-\d+\b"),
    re.compile(r"(?<![A-Za-z0-9-])REQ-\d+"),
    re.compile(r"(?<![A-Za-z0-9-])REQ-(?!SEQ-)[A-Z]+-\d+"),
]


def scan_files():
    files = set()
    for pattern in SCAN_GLOBS:
        files.update(f for f in REPO.glob(pattern) if f.is_file())
    return sorted(f.relative_to(REPO) for f in files)


def read_lines(path):
    return (REPO / path).read_text(encoding="utf-8").splitlines()


def collect_anchors(files):
    anchors = {}
    errors = []
    # The test matrix mirrors requirements owned by spec/; it defines an anchor only
    # when the spec does not.
    ordered = sorted(
        (f for f in files if f.suffix == ".md" and f.parts[0] in ("spec", "docs")),
        key=lambda f: f.as_posix() == "docs/test-matrix.md",
    )
    for path in ordered:
        mirror = path.as_posix() == "docs/test-matrix.md"
        in_fence = False
        for lineno, line in enumerate(read_lines(path), start=1):
            if line.startswith("```"):
                in_fence = not in_fence
            if in_fence:
                continue
            defined = (
                HEADING_DEF_RE.match(line)
                or BULLET_DEF_RE.match(line)
                or TABLE_DEF_RE.match(line)
            )
            if defined:
                anchor = defined.group(1)
                if mirror and anchor in anchors and anchors[anchor][0].parts[0] == "spec":
                    continue
                if anchor in anchors:
                    errors.append(
                        f"{path}:{lineno}: duplicate anchor {anchor} "
                        f"(first defined at {anchors[anchor][0]}:{anchors[anchor][1]})"
                    )
                else:
                    anchors[anchor] = (path, lineno)
            elif MALFORMED_HEADING_RE.match(line) and not line.startswith("## Tests for"):
                errors.append(f"{path}:{lineno}: malformed heading anchor: {line}")
    return anchors, errors


def collect_references(files, anchors):
    errors = []
    for path in files:
        for lineno, line in enumerate(read_lines(path), start=1):
            for token in TOKEN_RE.findall(line):
                if token not in anchors:
                    errors.append(f"{path}:{lineno}: dangling reference {token}")
            for legacy in LEGACY_RES:
                if legacy.search(line):
                    errors.append(f"{path}:{lineno}: legacy anchor form: {line.strip()[:100]}")
                    break
    return errors


def main():
    files = scan_files()
    anchors, errors = collect_anchors(files)
    if not anchors:
        errors.append("no anchors found under spec/ and docs/")
    errors += collect_references(files, anchors)
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    print(f"{len(anchors)} anchors, {len(errors)} errors")
    return 2 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
