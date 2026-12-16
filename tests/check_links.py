"""Check relative links, images and heading anchors in the documentation.

A link must point to a file or folder that Git tracks, with the same letter
case, so that it also works on GitHub. Other web addresses are not opened.
"""
from pathlib import Path, PurePosixPath
import posixpath
import re
import subprocess
import sys
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[1]
REPO = "https://github.com/krivokhatko/left4dead2-campaign6/"


def repository_files():
    # Tracked files and new files that are not ignored. Skip deleted ones.
    out = subprocess.run(["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
                         cwd=ROOT, capture_output=True, encoding="utf-8", check=True).stdout
    return {name for name in out.split("\0") if name and (ROOT / name).is_file()}


def slugs(path):
    found, counts, fenced = set(), {}, False
    for line in path.read_text(encoding="utf-8").splitlines():
        if line.lstrip().startswith("```"):
            fenced = not fenced
            continue
        # Markdown headings, and the HTML heading of a centered page title.
        match = None if fenced else (re.match(r"#{1,6}\s+(.*?)\s*#*\s*$", line) or
                                     re.match(r"\s*<h[1-6][^>]*>(.*?)</h[1-6]>\s*$", line))
        if not match:
            continue
        text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", match.group(1))
        text = re.sub(r"[`*_]", "", text)
        slug = re.sub(r"[^\w\- ]", "", text.lower(), flags=re.UNICODE).replace(" ", "-")
        n = counts.get(slug, 0)
        counts[slug] = n + 1
        found.add(slug if n == 0 else f"{slug}-{n}")
    return found


def targets(text):
    text = re.sub(r"```.*?```", "", text, flags=re.S)
    for match in re.finditer(r"\]\(([^)\s]+)\)", text):
        yield match.group(1)
    for match in re.finditer(r"(?:href|src)=\"([^\"]+)\"", text):
        yield match.group(1)


def main():
    files = repository_files()
    # Git names use forward slashes on each system. "." is the repository root.
    folders = {str(parent) for name in files for parent in PurePosixPath(name).parents}
    pages = sorted(name for name in files if name.endswith(".md"))
    templates = sorted(name for name in files if name.startswith(".github/") and name.endswith(".yml"))
    errors, checked = [], 0
    for page in pages + templates:
        text = (ROOT / page).read_text(encoding="utf-8")
        links = list(targets(text))
        if page in templates:
            links = re.findall(re.escape(REPO) + r"[^\s)\]>\"']+", text)
        for link in links:
            link = link.replace("&amp;", "&")
            if link.startswith(REPO + "blob/main/"):
                base, link = "", link[len(REPO + "blob/main/"):]
            elif re.match(r"[a-z]+:", link):
                continue
            else:
                base = posixpath.dirname(page)
            path, _, anchor = link.partition("#")
            target = posixpath.normpath(posixpath.join(base, unquote(path))) if path else page
            checked += 1
            if target == ".." or target.startswith("../"):
                errors.append(f"{page}: link leaves the repository {link}")
            elif target not in files and target not in folders:
                errors.append(f"{page}: missing file {link}")
            elif anchor and target.endswith(".md") and anchor not in slugs(ROOT / target):
                errors.append(f"{page}: missing anchor {link}")
    print(f"{checked} local links checked in {len(pages) + len(templates)} files")
    for error in errors:
        print("ERROR", error)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
