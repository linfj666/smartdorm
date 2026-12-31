# -*- coding: utf-8 -*-
"""Extract heading page numbers from the rendered report PDF outline.

The cover is an unnumbered page (PDF page index 0); the body section restarts
numbering at 1 on the contents page, so printed_page == PDF page index.
"""
from __future__ import annotations

import json
import sys
from pathlib import Path

from pypdf import PdfReader

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / "_build"


def flatten(items, out):
    for item in items:
        if isinstance(item, list):
            flatten(item, out)
        else:
            out.append(item)


def main():
    pdf_path = Path(sys.argv[1]) if len(sys.argv) > 1 else BUILD / "teacher_report_draft.pdf"
    reader = PdfReader(str(pdf_path))
    items = []
    flatten(reader.outline, items)
    page_map = {}
    for dest in items:
        title = dest.title
        page_map[title] = reader.get_destination_page_number(dest)
    expected_path = BUILD / "teacher_toc_headings.json"
    if expected_path.exists():
        expected = json.loads(expected_path.read_text(encoding="utf-8"))
        missing = [t for t in expected if t not in page_map]
        if missing:
            raise SystemExit("PDF outline missing headings: " + " | ".join(missing))
    out = BUILD / "teacher_toc_pages.json"
    out.write_text(json.dumps(page_map, ensure_ascii=False, indent=2), encoding="utf-8")
    print(f"wrote {out} ({len(page_map)} headings, {len(reader.pages)} pages)")
    for title in (expected if expected_path.exists() else page_map):
        print(f"{page_map.get(title, '?'):>3}  {title}")


if __name__ == "__main__":
    main()
