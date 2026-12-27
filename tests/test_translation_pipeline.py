"""Translation generator contract tests. Mock linguistics; no model download."""
import json
from pathlib import Path
import tempfile
import unittest
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import translate_catalog_pl as pl


class FakeTranslator:
    def __init__(self):
        self.seen = []

    def language(self, text):
        return "deu_Latn"

    def translate(self, lang, texts):
        self.seen.extend(texts)
        return ["Przetłumaczono: " + t for t in texts]


class PipelineTest(unittest.TestCase):
    def test_complete_preserves_manual_deduplicates_and_resumes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            dtc = root / "catalog/dtc"
            dtc.mkdir(parents=True)
            (dtc / "a.txt").write_text("000001\tFehler\n000002\tSpannung\n")
            (dtc / "b.txt").write_text("000003\tFehler\n000004\tPressure\n")
            (root / "catalog/catalog.json").write_text(json.dumps({"dtc_files": 2, "dtc_total": 4}))
            output = root / "catalog/pl/dtc"
            output.mkdir(parents=True)
            (output / "a.txt").write_text("000002\tNapięcie\n", encoding="utf-8")
            translator = FakeTranslator()
            cache = root / "out/cache.sqlite"
            with self.assertRaises(ValueError):
                pl.verify(root, output)
            pl.generate(root, output, cache, translator)
            self.assertEqual(sorted(translator.seen), ["Fehler", "Pressure"])
            self.assertEqual(pl.read_table(output / "a.txt")["000002"], "Napięcie")
            self.assertEqual(pl.verify(root, output)["missing_entries"], 0)
            again = FakeTranslator()
            pl.generate(root, output, cache, again)
            self.assertEqual(again.seen, [])
            (output / "b.txt").write_text("000003\tBłąd\n000005\tBłąd\n", encoding="utf-8")
            with self.assertRaises(ValueError):
                pl.verify(root, output)

    def test_bad_output_retries_without_losing_valid_batch(self):
        class Flaky(FakeTranslator):
            def translate(self, lang, texts):
                if len(texts) > 1:
                    return ["" if t == "Fehler" else "Napięcie" for t in texts]
                return ["Błąd"]
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            dtc = root / "catalog/dtc"
            dtc.mkdir(parents=True)
            (dtc / "a.txt").write_text("000001\tFehler\n000002\tSpannung\n000003\tCDKKROF - Klopfregelung Offset\n")
            (root / "catalog/catalog.json").write_text(json.dumps({"dtc_files": 1, "dtc_total": 3}))
            output = root / "catalog/pl/dtc"
            pl.generate(root, output, root / "out/cache.sqlite", Flaky())
            table = pl.read_table(output / "a.txt")
            self.assertEqual(table["000001"], "Błąd")
            self.assertEqual(table["000002"], "Napięcie")
            self.assertEqual(table["000003"], pl.MANUAL["CDKKROF - Klopfregelung Offset"])
            self.assertEqual(pl.verify(root, output)["missing_entries"], 0)

    def test_unresolved_keeps_cache_and_reports_exact_source(self):
        class Broken(FakeTranslator):
            def translate(self, lang, texts):
                return ["" if t == "Fehler" else "Napięcie" for t in texts]
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            dtc = root / "catalog/dtc"
            dtc.mkdir(parents=True)
            (dtc / "a.txt").write_text("000001\tFehler\n000002\tSpannung\n")
            (root / "catalog/catalog.json").write_text(json.dumps({"dtc_files": 1, "dtc_total": 2}))
            output = root / "catalog/pl/dtc"
            cache = root / "out/cache.sqlite"
            with self.assertRaisesRegex(RuntimeError, "1 unresolved"):
                pl.generate(root, output, cache, Broken())
            self.assertIn("Fehler", cache.with_suffix(".unresolved.tsv").read_text())
            self.assertFalse((output / "a.txt").exists())
            translator = FakeTranslator()
            pl.generate(root, output, cache, translator)
            self.assertEqual(translator.seen, ["Fehler"])
            self.assertEqual(pl.verify(root, output)["missing_entries"], 0)

    def test_repeated_output_rejected(self):
        with self.assertRaises(ValueError):
            pl.validate_model_output("błąd " * 20, "Fehler")

    def test_shards_complete_union(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            dtc = root / "catalog/dtc"
            dtc.mkdir(parents=True)
            for i in range(5):
                (dtc / f"{i}.txt").write_text(f"{i:06X}\tFault {i}\n")
            (root / "catalog/catalog.json").write_text(json.dumps({"dtc_files": 5, "dtc_total": 5}))
            output = root / "out/pl"
            for i in range(3):
                pl.generate(root, output, root / f"out/cache{i}.sqlite", FakeTranslator(), 3, i)
            self.assertEqual(pl.verify(root, output)["translated_entries"], 5)


if __name__ == "__main__":
    unittest.main()
