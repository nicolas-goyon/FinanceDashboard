#!/usr/bin/env python3
"""The .cpp files of src/ that clang-tidy must check for a change.

    git diff --name-only --diff-filter=d HEAD^1 HEAD | python tools/changed_sources.py

Prints one path per line: each changed .cpp file, and for each changed header
the .cpp files that include it directly. A change of .clang-tidy selects every
file. Prints nothing when no file is concerned. See CI-CD.md (the clang-tidy job).
"""
import re
import sys
from pathlib import Path

INCLUDE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.MULTILINE)


def select(changed, root):
    """The sorted paths (relative to root, with /) of the files to check."""
    root = Path(root)
    sources = {p.relative_to(root).as_posix(): p for p in (root / "src").rglob("*.cpp")}
    if ".clang-tidy" in changed:
        return sorted(sources)
    selected = {path for path in changed if path in sources}
    headers = {Path(path).name for path in changed
               if path.startswith("src/") and path.endswith(".h")}
    if headers:
        for path, file in sources.items():
            text = file.read_text(encoding="utf-8", errors="replace")
            # By file name: an include can be relative to src/ or to the file.
            if any(name.rsplit("/", 1)[-1] in headers for name in INCLUDE.findall(text)):
                selected.add(path)
    return sorted(selected)


if __name__ == "__main__":
    changed_files = {line.strip() for line in sys.stdin if line.strip()}
    for source in select(changed_files, Path(__file__).resolve().parent.parent):
        print(source)
