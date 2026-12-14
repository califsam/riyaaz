"""Builds web/dist/riyaz.html: the page template with web/src/core.js inlined.
Run: python3 web/build.py"""
from pathlib import Path
here = Path(__file__).parent
page = (here / "src/index.html").read_text().replace("/*CORE*/", (here / "src/core.js").read_text())
(here / "dist").mkdir(exist_ok=True)
(here / "dist/riyaz.html").write_text(page)
print("wrote", here / "dist/riyaz.html", len(page), "bytes")
