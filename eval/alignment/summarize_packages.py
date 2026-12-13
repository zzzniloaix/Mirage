#!/usr/bin/env python3
"""What each tool says of a package that it does not say of the package's control.
Usage: summarize_packages.py <runs dir>   (the output of run_packages.sh)
Mirage: the errors and warnings of the JSON reports. Apple: the titles of the validator's messages
(old release: lines "Error: ..." / "Warning: ..."; new release: lines "<code>: ...") and the issue
titles of hlsreport's page, as sets; the control's set is taken off."""
import json, os, re, sys, html
R = sys.argv[1]
CONTROL = {"marker-early": "control", "audio-short": "control", "cmaf-audio-short": "cmaf-control"}
def mirage(d):
    out = []
    p = os.path.join(R, d, "hlscheck.json")
    j = json.load(open(p))
    for v in j.get("findings", []):
        if v.get("severity") in ("error", "warning"): out.append("conformance %s: %s" % (v["severity"], v["title"]))
    for f in (j.get("markers") or {}).get("findings", []):
        if f.get("severity") in ("error", "warning"): out.append("markers %s: %s" % (f["severity"], f["title"]))
    for f in (j.get("alignment") or {}).get("findings", []):
        if f["severity"] in ("error", "warning"): out.append("alignment %s: %s" % (f["severity"], f["title"]))
    p = os.path.join(R, d, "crosscheck.json")
    if os.path.exists(p):
        for f in json.load(open(p))["findings"]:
            if f["severity"] in ("error", "warning"): out.append("crosscheck %s: %s" % (f["severity"], f["title"]))
    return out
def apple(d, rel):
    s = set()
    log = open(os.path.join(R, d, "msv-%s.log" % rel), errors="replace").read()
    for m in re.finditer(r"^(?:Error|Warning): (.+)$|^\d{6}: (.+)$", log, re.M): s.add("validator: " + (m.group(1) or m.group(2)).strip())
    page = os.path.join(R, d, "hlsreport-%s.html" % rel)
    if os.path.exists(page):
        t = open(page, errors="replace").read()
        for m in re.finditer(r"<(?:h3|h4|summary|td class=\"issue[^\"]*\"|span class=\"issue-title\")[^>]*>(.*?)</", t, re.S):
            x = re.sub(r"<[^>]+>", "", html.unescape(m.group(1))).strip()
            x = re.sub(r"\s*\[#-?\d+\]$", "", x)
            x = re.sub(r"^\d+\.\s*", "", x)   # the page numbers its issues
            if 8 < len(x) < 160: s.add("hlsreport: " + x)
    return s
for d in ("control", "cmaf-control"):
    print("== %s (control)" % d)
    for x in mirage(d): print("   mirage  ", x)
    for rel in ("old", "new"): print("   apple %s: %d message and issue titles" % (rel, len(apple(d, rel))))
for d, c in CONTROL.items():
    print("== %s (against %s)" % (d, c))
    mc = set(mirage(c))
    for x in mirage(d):
        if x not in mc: print("   mirage  ", x)
    for rel in ("old", "new"):
        extra = sorted(apple(d, rel) - apple(c, rel)); gone = sorted(apple(c, rel) - apple(d, rel))
        for x in extra: print("   apple %s +" % rel, x)
        for x in gone: print("   apple %s -" % rel, x)
        if not extra and not gone: print("   apple %s: the same titles as its control" % rel)
