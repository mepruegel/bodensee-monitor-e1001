# -*- coding: utf-8 -*-
"""Prüft, ob die Glyphensätze in der YAML alle Zeichen abdecken, die der
Layout-Code und die Szenariodaten tatsächlich ausgeben. Ein fehlendes Zeichen
erscheint auf dem E-Paper sonst als leeres Kästchen."""
import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def literals(path):
    """Alle String-Literale einer C++-Datei, \\uXXXX bereits aufgelöst."""
    src = io.open(path, encoding="utf-8").read()
    out = set()
    for lit in re.findall(r'"((?:[^"\\]|\\.)*)"', src):
        s = re.sub(r"\\u([0-9a-fA-F]{4})", lambda m: chr(int(m.group(1), 16)), lit)
        s = s.replace('\\"', '"').replace("\\\\", "\\").replace("\\n", "")
        out.add(s)
    return out


def main():
    chars = set()
    for f in ("bodensee_geo.h", "bodensee_layout.h"):
        for lit in literals(ROOT + "/" + f):
            # Formatangaben sind keine Ausgabe
            if lit.startswith("%") and len(lit) <= 3:
                continue
            for ch in re.sub(r"%[-+ #0-9.*]*[a-zA-Z]", "", lit):
                if ch.isprintable():
                    chars.add(ch)

    # Zeichen, die erst zur Laufzeit entstehen
    chars |= set("0123456789 ,.:+-/")
    chars |= set("−°·×±")  # − ° · × ±

    # Alle Glyphensätze der YAML zusammennehmen: die beiden Anker und die
    # Sätze, die einzelne Schriften direkt mitbringen (z.B. f_trend mit "±").
    y = io.open(ROOT + "/esphome-reterminal-e1001-trmnl03.yaml", encoding="utf-8").read()
    have = set()
    for m in re.finditer(r'glyphs: (?:&\w+ )?"((?:[^"\\]|\\.)*)"', y):
        have |= set(m.group(1).replace('\\"', '"'))

    # Unterstriche stammen aus C++-Bezeichnern, nicht aus Anzeigetexten
    chars.discard("_")

    missing = sorted(c for c in chars if c not in have)
    print("Zeichen im Inhalt: %d" % len(chars))
    print("Glyphen vorhanden: %d" % len(have))
    if missing:
        print("FEHLT: " + "".join(missing))
        for c in missing:
            print("    %r  U+%04X" % (c, ord(c)))
        return 1
    print("vollstaendig abgedeckt")
    return 0


if __name__ == "__main__":
    sys.exit(main())
