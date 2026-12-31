"""Make the files of the web page as small as possible. The build runs this.

    python make_page.py <esbuild> <page folder> <changelog> <output folder>

esbuild puts all scripts in one file, and removes comments, spaces and long names. After that, gzip
compresses every file. The browser unpacks them.
"""
import gzip
import subprocess
import sys
from pathlib import Path


def minify(esbuild, source):
    """@returns The minified file, with everything that it imports"""
    options = ["--bundle", "--minify", "--format=esm", "--external:/fonts/*", "--log-level=warning"]
    return subprocess.run([esbuild, source, *options], check=True, stdout=subprocess.PIPE).stdout


def main():
    esbuild = sys.argv[1]
    page, changelog, output = (Path(argument) for argument in sys.argv[2:])
    files = {
        "index.html": (page / "index.html").read_bytes(),
        "style.css": minify(esbuild, page / "style.css"),
        "app.js": minify(esbuild, page / "app.js"),
        "changelog.md": changelog.read_bytes(),
    }
    output.mkdir(parents=True, exist_ok=True)
    for name, data in files.items():
        # Without a time in the file, the same page always gives the same firmware.
        (output / f"{name}.gz").write_bytes(gzip.compress(data, 9, mtime=0))


main()
