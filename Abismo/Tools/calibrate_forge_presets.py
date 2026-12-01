#!/usr/bin/env python3
"""Writes the measured LEVELs into the FORGE factory kits.
Usage: calibrate_forge_presets.py <Abismo folder>"""
import os, re, subprocess, sys, tempfile

root = sys.argv[1]
header = os.path.join(root, "Source", "DSP", "ForgeParams.h")
exe = os.path.join(tempfile.mkdtemp(), "forgelevels")
subprocess.run(["g++", "-std=c++20", "-O2", "-I" + root, os.path.join(root, "Tools", "calibrate_forge_presets.cpp"), "-o", exe], check=True)
rows = [l.split("|") for l in subprocess.run([exe], capture_output=True, text=True, check=True).stdout.splitlines()]
names = {0: "KLevel", 1: "SLevel", 2: "HClosedLevel", 3: "HOpenLevel"}
text = open(header, encoding="utf-8").read()
start = text.index("static const std::array<Preset")
head, body = text[:start], text[start:]
entries = re.split(r'(?=\n  \{"[A-Za-z0-9 /\-]+", \{)', body)
out = [entries[0]]
for i, entry in enumerate(entries[1:]):
    for idx, voice, level in rows:
        if int(idx) != i:
            continue
        name = names[int(voice)]
        value = "%.1f" % float(level)
        if re.search(r"\{%s,[-0-9.]+f?\}" % name, entry):
            entry = re.sub(r"\{%s,[-0-9.]+f?\}" % name, "{%s,%s}" % (name, value), entry)
        else:
            entry = entry.replace("{-1,0}", "{%s,%s},{-1,0}" % (name, value))
    out.append(entry)
open(header, "w", encoding="utf-8").write(head + "".join(out))
print("calibrated", len(rows) // 4, "kits")
