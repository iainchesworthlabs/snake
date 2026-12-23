#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Remove the attribution lines that Claude Code adds to a pull request description.

    python3 tools/ci/strip_pr_attribution.py < description.md > stripped.md

Only a whole line in one of the known forms is removed, so a sentence that names the tool stays, and so does everything
inside a fenced code block. A horizontal rule directly above a removed line goes with it. A description with none of these
lines is written back unchanged. The squash merge uses the description as the commit message (docs/ci.md, "The description
of a pull request").
"""

from __future__ import annotations

import re
import sys

ATTRIBUTION = [re.compile(pattern, re.I) for pattern in (
    # The footer, with or without the emoji, the italics and the link.
    r"(?:\U0001F916\s*)?[_*]?Generated (?:with|by) (?:\[Claude Code\]\([^)]*\)|Claude Code)[_*]?\.?",
    # The link to the session on a line of its own, bare or as a trailer.
    r"(?:Claude-Session:\s*)?<?https://claude\.ai/code/\S+",
    # The two lines at the top of a pull request that a project thread opens.
    r"<!--\s*claude-[a-z-]*attribution\b.*-->",
    r"_Requested by .*\]\(https://claude\.ai/code/[^)]*\)_",
    r"Co-Authored-By\s*:\s*Claude\b.*",
)]
RULE = re.compile(r"-{3,}|\*{3,}|_{3,}")
FENCE = re.compile(r"\s{0,3}(`{3,}|~{3,})(.*)")


def is_attribution(line: str) -> bool:
    return any(pattern.fullmatch(line.strip()) for pattern in ATTRIBUTION)


def strip_attribution(body: str) -> str:
    kept: list[str] = []
    removed = False
    fence = ""
    for line in body.splitlines():
        mark = FENCE.match(line)
        if fence:
            if mark and mark.group(1).startswith(fence) and not mark.group(2).strip():
                fence = ""
        elif mark:
            fence = mark.group(1)
        elif is_attribution(line):
            removed = True
            while kept and not kept[-1].strip():
                kept.pop()
            if kept and RULE.fullmatch(kept[-1].strip()):
                kept.pop()
            # Keeps the text above and below the removed line in separate paragraphs.
            kept.append("")
            continue
        if not line.strip() and removed and kept and not kept[-1].strip():
            continue
        kept.append(line)
    return "\n".join(kept).strip() if removed else body


def main() -> int:
    # Bytes, so that Windows does not change the encoding or the line endings.
    sys.stdout.buffer.write(strip_attribution(sys.stdin.buffer.read().decode("utf-8")).encode("utf-8"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
