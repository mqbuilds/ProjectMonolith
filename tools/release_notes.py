"""Turns GitHub's generated release notes into a short list grouped by change type.

GitHub writes "* feat: title by @author in <link>/pull/N" for each merged pull request. With one
maintainer the author, the link and "New Contributors" are noise, so this keeps "- Title (#N)" under
New, Fixes, Faster or Other, and the Full Changelog link.

Usage: python tools/release_notes.py < generated.md > grouped.md
"""
import re
import sys

GROUPS = {"feat": "New", "fix": "Fixes", "perf": "Faster"}
ORDER = ["New", "Fixes", "Faster", "Other"]
PULL = re.compile(r"^\* (?:(\w+): )?(.+) by @\S+ in https://\S+/pull/(\d+)$")


def group(generated: str) -> str:
    entries = [m.groups() for m in map(PULL.match, generated.splitlines()) if m]
    heading = lambda kind: GROUPS.get(kind, "Other")
    sections = [
        f"### {name}\n" + "".join(f"- {title[0].upper()}{title[1:]} (#{number})\n"
                                  for kind, title, number in entries if heading(kind) == name)
        for name in ORDER if any(heading(kind) == name for kind, _, _ in entries)
    ]
    changelog = [line for line in generated.splitlines() if line.startswith("**Full Changelog**")]
    body = ("## What's Changed\n\n" + "\n".join(sections) + "\n") if sections else ""
    return body + "\n".join(changelog) + "\n"


if __name__ == "__main__":
    sys.stdout.write(group(sys.stdin.read()))
