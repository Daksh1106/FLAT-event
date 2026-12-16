import os
import re
import shutil
import subprocess
from typing import Optional

_DOT_CANDIDATES = [
    shutil.which("dot"),
    r"C:\Program Files\Graphviz\bin\dot.exe",
    r"C:\Program Files (x86)\Graphviz\bin\dot.exe",
]


def find_dot_binary() -> Optional[str]:
    """Locate the Graphviz `dot` executable on PATH or standard install locations."""
    for candidate in _DOT_CANDIDATES:
        if candidate and os.path.isfile(candidate):
            return candidate
    return None


def render_dot_svg(dot_source: str, timeout: float = 5.0) -> Optional[str]:
    """Render a Graphviz DOT string to a clean inline-ready SVG string."""
    if not dot_source or not dot_source.strip():
        return None

    dot_bin = find_dot_binary()
    if not dot_bin:
        return None

    try:
        proc = subprocess.run(
            [dot_bin, "-Tsvg"],
            input=dot_source,
            capture_output=True,
            text=True,
            encoding="utf-8",
            timeout=timeout,
            check=False,
        )
    except (subprocess.SubprocessError, OSError):
        return None

    if proc.returncode != 0 or not proc.stdout:
        return None

    svg = proc.stdout
    match = re.search(r"<svg\b[\s\S]*</svg>", svg)
    if not match:
        return None
    clean_svg = match.group(0)
    clean_svg = re.sub(
        r"<svg\b",
        '<svg role="img" aria-label="FLAT automaton or parse tree diagram"',
        clean_svg,
        count=1,
    )
    return clean_svg
