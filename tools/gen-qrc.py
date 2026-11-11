#!/usr/bin/env python3
"""Napravi resources.qrc od svega u qml/ i data/. Pokreni posle dodavanja teme ili QML fajla."""
import os

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
files = []
for top in ("qml", "data"):
    for folder, _, names in os.walk(os.path.join(root, top)):
        for name in names:
            files.append(os.path.relpath(os.path.join(folder, name), root))
with open(os.path.join(root, "resources.qrc"), "w", encoding="utf-8") as out:
    out.write('<RCC>\n  <qresource prefix="/">\n')
    for path in sorted(files):
        out.write(f"    <file>{path}</file>\n")
    out.write("  </qresource>\n</RCC>\n")
print(len(files), "fajlova")
