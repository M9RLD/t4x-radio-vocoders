#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""feed-page.py SITE: index.html for people, from SITE/index.json: what the
feed is, how to add it on the phone, and each module in it."""
import html
import json
import os
import sys

d = sys.argv[1]
with open(os.path.join(d, "index.json")) as f:
    feed = json.load(f)
src = os.path.join(d, "source")
sources = sorted(os.listdir(src)) if os.path.isdir(src) else []
rows = []
for a in feed["apps"]:
    e = {k: html.escape(str(v)) for k, v in a.items()}
    s = [x for x in sources if x == f'{a["id"]}-{a["version"]}-source.tar.gz']
    srcl = f'<p>Source of this build: <a href="source/{html.escape(s[0])}">{html.escape(s[0])}</a></p>' if s else ""
    rows.append(f'<h2>{e["name"]} <small>{e["version"]}</small></h2><p>{e["description"]}</p>'
                f'<p><a href="{e["url"]}">{e["url"]}</a>, {a["size"]} bytes, SHA-256 <code>{e["sha256"]}</code></p>{srcl}')
print(f"""<!doctype html><meta charset="utf-8"><title>Vocoders for RadioHead</title>
<style>body{{font-family:sans-serif;max-width:860px;margin:2em auto;padding:0 1em}}code{{font-size:80%}}</style>
<h1>Vocoders for RadioHead</h1>
<p>A feed for the yealink-t4x-linux firmware: codec modules for the RadioHead app, so it can do digital
voice modes without a vocoder device. To use one, install RadioHead, add the address of this page's
<a href="index.json">index.json</a> on the phone under Settings, Apps, Feeds, then install the module
from RadioHead's page. Modules need firmware with app API level 13.</p>
<p>Source: <a href="https://github.com/marrold/t4x-radio-vocoders">marrold/t4x-radio-vocoders</a>.
Updated {html.escape(feed["generated"])}.</p>
{"".join(rows)}""")
