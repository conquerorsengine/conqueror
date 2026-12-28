#!/usr/bin/env python3
"""Writes the README badges (release, tests, license, stars, contributors) as SVG files.

The badges are made here, from GitHub's own API, instead of coming from a badge website, so a badge
service being down can never leave broken pictures in the README. The .github/workflows/badges.yml
workflow runs this script and keeps the files on the `badges` branch.

Usage: make_badges.py <output-dir>      (REPO and GITHUB_TOKEN are read from the environment)
"""
import json
import math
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


def star_points(cx, cy, r_out=6.0, r_in=2.5):
    pts = []
    for i in range(10):
        a = math.pi / 2 + i * math.pi / 5
        r = r_out if i % 2 == 0 else r_in
        pts.append(f"{cx + r * math.cos(a):.2f},{cy - r * math.sin(a):.2f}")
    return " ".join(pts)


def badge(label, value, color, star=False):
    icon = 16 if star else 0          # room for the star in front of the label
    lw = text_width(label) + 12 + icon
    vw = text_width(value) + 12
    w = lw + vw
    lt, vt = escape(label), escape(value)
    star_svg = f'<polygon points="{star_points(11, 10.4)}" fill="#e3b341"/>' if star else ""
    lx = lw / 2 + icon / 2
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="20" role="img" aria-label="{lt}: {vt}">
  <title>{lt}: {vt}</title>
  <clipPath id="r"><rect width="{w}" height="20" rx="3" fill="#fff"/></clipPath>
  <linearGradient id="s" x2="0" y2="100%"><stop offset="0" stop-color="#bbb" stop-opacity=".1"/><stop offset="1" stop-opacity=".1"/></linearGradient>
  <g clip-path="url(#r)">
    <rect width="{lw}" height="20" fill="{LABEL_BG}"/>
    <rect x="{lw}" width="{vw}" height="20" fill="{color}"/>
    <rect width="{w}" height="20" fill="url(#s)"/>
  </g>
  {star_svg}
  <g font-family="Verdana,Geneva,DejaVu Sans,sans-serif" font-size="11" text-anchor="middle">
    <g fill="#010101" fill-opacity=".3">
      <text x="{lx:.1f}" y="15" textLength="{lw - 12 - icon}" lengthAdjust="spacingAndGlyphs">{lt}</text>
      <text x="{lw + vw / 2:.1f}" y="15" textLength="{vw - 12}" lengthAdjust="spacingAndGlyphs">{vt}</text>
    </g>
    <g fill="#fff">
      <text x="{lx:.1f}" y="14" textLength="{lw - 12 - icon}" lengthAdjust="spacingAndGlyphs">{lt}</text>
      <text x="{lw + vw / 2:.1f}" y="14" textLength="{vw - 12}" lengthAdjust="spacingAndGlyphs">{vt}</text>
    </g>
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


def stars():
    data, _ = api("")
    return str(data["stargazers_count"])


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
        "stars": lambda: ("stars", stars(), VALUE_BG),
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
            f.write(badge(label, value, color, star=(name == "stars")))
        print(name + ": " + label + " " + value)


main()
