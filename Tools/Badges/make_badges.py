#!/usr/bin/env python3
"""Writes the README badges (release, tests, license, contributors) as SVG files.

The badges are made here, from GitHub's own API, instead of coming from a badge website, so a badge
service being down can never leave broken pictures in the README. The .github/workflows/badges.yml
workflow runs this script and keeps the files on the `badges` branch.

Usage: make_badges.py <output-dir>      (REPO and GITHUB_TOKEN are read from the environment)
"""
import json
import os
import re
import sys
import urllib.request
from xml.sax.saxutils import escape

REPO = os.environ.get("REPO", "conquerorsengine/conqueror")
TOKEN = os.environ.get("GITHUB_TOKEN", "")
LABEL_BG = "#141418"   # the website's card colour
VALUE_BG = "#2563eb"   # the website's blue
GREEN = "#2ea043"
RED = "#cf222e"

NARROW = set("il.,:;|!'1 ")
WIDE = set("mwMW@")


def text_width(text):
    w = 0.0
    for ch in text:
        w += 3.2 if ch in NARROW else 8.6 if ch in WIDE else 6.8 if ch.isupper() else 5.9
    return max(int(w + 0.5), 9)


def badge(label, value, color):
    lw = text_width(label) + 12
    vw = text_width(value) + 12
    w = lw + vw
    lt, vt = escape(label), escape(value)
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="20" role="img" aria-label="{lt}: {vt}">
  <title>{lt}: {vt}</title>
  <clipPath id="r"><rect width="{w}" height="20" rx="3" fill="#fff"/></clipPath>
  <g clip-path="url(#r)">
    <rect width="{lw}" height="20" fill="{LABEL_BG}"/>
    <rect x="{lw}" width="{vw}" height="20" fill="{color}"/>
  </g>
  <g fill="#fff" font-family="Verdana,Geneva,DejaVu Sans,sans-serif" font-size="11" text-anchor="middle">
    <text x="{lw / 2:.1f}" y="14" textLength="{lw - 12}" lengthAdjust="spacingAndGlyphs">{lt}</text>
    <text x="{lw + vw / 2:.1f}" y="14" textLength="{vw - 12}" lengthAdjust="spacingAndGlyphs">{vt}</text>
  </g>
</svg>
'''


def api(path):
    req = urllib.request.Request("https://api.github.com/repos/" + REPO + path)
    req.add_header("Accept", "application/vnd.github+json")
    req.add_header("User-Agent", "cq-badges")
    if TOKEN:
        req.add_header("Authorization", "Bearer " + TOKEN)
    with urllib.request.urlopen(req, timeout=30) as r:
        return json.load(r), r.headers


def release():
    data, _ = api("/releases/latest")
    return data["tag_name"]


def contributors():
    data, headers = api("/contributors?per_page=1&anon=1")
    link = headers.get("Link", "")
    m = re.search(r'[?&]page=(\d+)>; rel="last"', link)
    return int(m.group(1)) if m else len(data)


def tests():
    data, _ = api("/actions/workflows/ci.yml/runs?branch=main&status=completed&per_page=20")
    for run in data.get("workflow_runs", []):
        if run.get("conclusion") == "success":
            return "passing", GREEN
        if run.get("conclusion") == "failure":
            return "failing", RED
    return "unknown", "#6e7781"


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    jobs = {
        "release": lambda: ("release", release(), VALUE_BG),
        "tests": lambda: ("tests",) + tests(),
        "license": lambda: ("license", "MPL-2.0", VALUE_BG),
        "contributors": lambda: ("contributors", str(contributors()), VALUE_BG),
    }
    for name, make in jobs.items():
        path = os.path.join(out, name + ".svg")
        try:
            label, value, color = make()
        except Exception as e:  # keep the old file when GitHub's API does not answer
            print(name + ": kept the old file (" + str(e) + ")")
            continue
        with open(path, "w", encoding="utf-8") as f:
            f.write(badge(label, value, color))
        print(name + ": " + label + " " + value)


main()
