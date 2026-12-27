"""Integrity checks for the Polish catalog overlays (no modification to original DTCs)."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
CAT = ROOT / "catalog"


def load(path):
    entries = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        code, text = line.split("\t", 1)
        assert re.fullmatch(r"[0-9A-F]{6}", code), (path, code)
        assert code not in entries, (path, code)
        assert text.strip(), (path, code)
        entries[code] = text
    return entries


def main():
    count = 0
    files = sorted((CAT / "pl/dtc").glob("*.txt"))
    assert files
    for path in files:
        translated = load(path)
        original = load(CAT / "dtc" / path.name)
        assert translated.keys() <= original.keys(), path
        for code, text in translated.items():
            assert len(text.encode("utf-8")) <= 1000, (path, code)
        assert len(("pl-dtc-" + path.name).encode()) < 32
        count += len(translated)
    groups = {row.split("\t")[6][2:] for row in (CAT / "ecus.tsv").read_text(encoding="utf-8").splitlines()}
    source = (ROOT / "src/catalog.c").read_text(encoding="utf-8")
    table = source.split("static const PlText pl_groups[] = {", 1)[1].split("};", 1)[0]
    assert groups <= set(re.findall(r'\{"([^"]+)",', table)), "Missing Polish ECU group"
    print(f"test_localization OK: {count} DTC translations, {len(files)} overlays, {len(groups)} ECU categories")


if __name__ == "__main__":
    main()
