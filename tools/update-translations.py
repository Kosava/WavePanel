#!/usr/bin/env python3
"""Osveži i18n/*.ts posle izmene teksta u kodu (treba lupdate iz qt6-tools).

    python3 tools/update-translations.py

Izvorni tekst je na engleskom. Novi tekstovi ulaze u .ts kao neprevedeni; prevod se upisuje
u Qt Linguistu (linguist6 i18n/wavepanel_sr.ts) ili ručno, pa se pri buildu ugrađuje sam.
Tekstovi iz data/plugins.json (naslovi i opisi u podešavanjima) idu u kontekst "plugins".
Novi jezik: napravi i18n/wavepanel_<kod>.ts (npr. kopija sr fajla sa language="de" i
praznim prevodima) i pokreni ovu skriptu.
"""
import glob, json, os, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def find_lupdate():
    for name in ("lupdate6", "lupdate-qt6"):
        if shutil.which(name):
            return shutil.which(name)
    for path in ("/usr/lib/qt6/bin/lupdate", "/usr/lib/x86_64-linux-gnu/qt6/bin/lupdate"):
        if os.path.exists(path):
            return path
    # obično "lupdate" može da bude i Qt 5 (qtchooser), pa je poslednji izbor
    if shutil.which("lupdate"):
        return shutil.which("lupdate")
    sys.exit("lupdate nije nađen (Arch: pacman -S qt6-tools)")

def schema_strings(path):
    data = json.load(open(os.path.join(ROOT, "data/plugins.json"), encoding="utf-8"))
    seen = []
    for name in data.get("_order", []):
        plugin = data[name]
        for text in [plugin.get("title"), plugin.get("description")] + \
                [o.get(k) for o in plugin.get("options", []) for k in ("label", "hint")]:
            if text and text not in seen:
                seen.append(text)
    with open(path, "w", encoding="utf-8") as out:
        out.write("// generisano iz data/plugins.json — samo za lupdate\n")
        for text in seen:
            out.write('QT_TRANSLATE_NOOP("plugins", %s);\n' % json.dumps(text, ensure_ascii=False))
    return len(seen)

def main():
    lupdate = find_lupdate()
    ts_files = sorted(glob.glob(os.path.join(ROOT, "i18n", "*.ts")))
    if not ts_files:
        sys.exit("nema i18n/*.ts")
    with tempfile.TemporaryDirectory() as tmp:
        schema = os.path.join(tmp, "plugins_schema.cpp")
        n = schema_strings(schema)
        cmd = [lupdate, "-locations", "none", "-no-obsolete", "-extensions", "cpp,h,qml",
               os.path.join(ROOT, "src"), os.path.join(ROOT, "qml"), schema, "-ts"] + ts_files
        subprocess.run(cmd, check=True)
    print(f"plugins.json: {n} tekstova")

if __name__ == "__main__":
    main()
