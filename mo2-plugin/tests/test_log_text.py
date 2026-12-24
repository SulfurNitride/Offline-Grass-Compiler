"""Tests for the log's wording and the compiler's command line.

log_text needs neither Qt nor MO2, so its tests run anywhere:

  python3 mo2-plugin/tests/test_log_text.py

The command-line tests are skipped where PyQt6 is missing.
"""
from __future__ import annotations

import importlib
import sys
import types
import unittest
from pathlib import Path

PLUGIN = Path(__file__).resolve().parent.parent / "offline_grass_compiler"


# The package's __init__ needs MO2's mobase module, so its modules are loaded
# into a stand-in package.
PACKAGE = "ogc_plugin"
package = types.ModuleType(PACKAGE)
package.__path__ = [str(PLUGIN)]
sys.modules[PACKAGE] = package


def load(name: str):
    return importlib.import_module(f"{PACKAGE}.{name}")


log_text = load("log_text")
try:
    runner = load("runner")
except ImportError:
    runner = None


def lines(event, skip_unreadable=True, windows=False):
    return log_text.event_lines(event, skip_unreadable=skip_unreadable, windows=windows)


class LogText(unittest.TestCase):
    def test_events_the_log_does_not_show(self):
        for kind in ("scan", "progress", "complete", "output"):
            self.assertEqual(lines({"event": kind}), [])
        self.assertEqual(lines({"event": "object-aware-summary", "cliff_relocations": 0}), [])

    def test_unreadable_mesh_error_offers_the_skip_option_once(self):
        event = {"event": "error", "message": "grass geometry meshes/a.nif: bad"}
        self.assertEqual(len(lines(event)), 1)
        offered = lines(event, skip_unreadable=False)
        self.assertEqual(offered[0], "Error: grass geometry meshes/a.nif: bad")
        self.assertIn(log_text.ISSUES_URL, offered[1])
        self.assertEqual(lines({"event": "error", "message": "x"}, skip_unreadable=False), ["Error: x"])

    def test_worldspace_filter(self):
        self.assertEqual(
            lines({"event": "worldspace-filter", "selected": 2, "skipped": ["A"], "unknown": ["B"]}),
            ["Building 2 worldspaces; left out: A.",
             "Worldspaces chosen or left out that are not in this load order: B."])

    def test_missing_model(self):
        known = lines({"event": "missing-grass-model",
                       "model_path": "meshes\\landscape\\grass\\DLC02VolcanicAshRocks01.nif"})
        self.assertIn("never shipped", known[0])
        other = lines({"event": "missing-grass-model", "model_path": "meshes/a.nif",
                       "grass": "Some.esp:12"})
        self.assertIn("from Some.esp", other[0])

    def test_unreadable_model_asks_for_a_report(self):
        text = lines({"event": "unreadable-grass-model", "model_path": "meshes/a.nif",
                      "grass": "Some.esp:12", "error": "bad", "source": "mod"})
        self.assertEqual(len(text), 3)
        self.assertIn(log_text.ISSUES_URL, text[2])

    def test_object_settings(self):
        text = lines({"event": "object-settings", "warnings": ["w"], "grass_cliffs": True,
                      "cliff_instances": 1234, "ignored_instances": 5})
        self.assertEqual(text, ["NGIO setting skipped, as NGIO skips it: w",
                                "Grass cliffs: 1,234 cliff objects.",
                                "Ignoring 5 objects (Ray-cast-ignore-forms)."])

    FAILED = {
        "event": "failed-cells", "status": "unsupported-water", "error": "x",
        "worldspace_editor_id": "Realm", "water_status": "missing-parent", "cells": 1200,
        "examples": [[3, -2], [4, -2]],
        "records": [
            {"type": "WRLD", "form_key": "a.esm:000800", "plugin": "A Patch.esp",
             "path": "D:\\List\\mods\\Realm Patch\\A Patch.esp"},
            {"type": "LAND", "form_key": "a.esm:000B00", "plugin": "A.esm",
             "path": "/games/Skyrim/Data/A.esm"}]}

    def test_failed_cells(self):
        self.assertEqual(lines(self.FAILED), [
            "Skipped 1,200 cells in Realm (3,-2), (4,-2) \u2026: the water height is unknown "
            "(missing-parent).",
            "  worldspace a.esm:000800, last changed by A Patch.esp (mod \u201cRealm Patch\u201d)"
            " \u2013 likely cause",
            "  land a.esm:000B00, last changed by A.esm"])
        self.assertEqual(log_text.skipped_cells(self.FAILED),
                         (1200, "A Patch.esp (mod \u201cRealm Patch\u201d)"))

    def test_unusable_land(self):
        event = {"event": "landscape-failure", "landscape": "a.esm:000B00", "cell": None,
                 "plugin": "B.esp", "path": "/l/mods/B/B.esp", "error": "bad"}
        self.assertEqual(len(lines(event)), 2)
        self.assertEqual(log_text.skipped_cells(event), (1, "B.esp (mod \u201cB\u201d)"))

    def test_skipped_cells_warning(self):
        text = log_text.skipped_cells_warning({"A.esp": 1, "B.esp": 1200}, built=True)
        self.assertTrue(text.startswith("1,201 cells could not be built and were skipped. "
                                        "Every other cell was built."))
        self.assertLess(text.index("B.esp: 1,200"), text.index("A.esp: 1"))
        self.assertIn("Nexus", text)
        self.assertIn(log_text.ISSUES_URL, text)
        self.assertIn("nothing was changed",
                      log_text.skipped_cells_warning({"A.esp": 1}, built=False))

    def test_phase_times(self):
        event = {"event": "phase-times", "total_seconds": 12.0, "object_scene_build_seconds": 3.0,
                 "phases": [
                     {"phase": "scan", "seconds": 2.0, "items": 10,
                      "slowest": {"item": "A.esp", "seconds": 1.0}},
                     {"phase": "write", "seconds": 10.0, "items": 2000,
                      "parts": [{"name": "publishing", "seconds": 4.0}]},
                     {"phase": "new-step", "seconds": 0.0}]}
        self.assertEqual(lines(event), [
            "Time by step (compiler 12.0 s):",
            "  Read plugins: 2.00 s – 10 plugins, 5/s; slowest A.esp (1.00 s)",
            "  Write files: 10.0 s – 2,000 files, 200/s [publishing 4.00 s]",
            "  new-step: 0.00 s",
            "  Object scene (built alongside the steps above): 3.00 s",
            "Longest step: Write files (10.0 s)."])
        self.assertIn("antivirus", lines(event, windows=True)[-1])


@unittest.skipIf(runner is None, "PyQt6 is not installed")
class CommandLine(unittest.TestCase):
    def arguments(self, **options):
        return runner.compiler_arguments(runner.BuildOptions(**options), "G", "in.txt")

    def test_worldspaces(self):
        self.assertEqual(self.arguments(only_worldspaces=["A", "B"], skip_worldspaces=["C"])[4:],
                         ["--only-worldspaces", "A;B", "--skip-worldspaces", "C", "@in.txt"])

    def test_vanilla_ignores_ngio_options(self):
        self.assertEqual(self.arguments(ray_arguments=["--ngio-ray-width", "1"], grass_cliffs=True),
                         ["--mode", "engine-matching", "--generate-grass", "G", "@in.txt"])

    def test_ngio(self):
        self.assertEqual(
            self.arguments(object_aware=True, extend_grass_count=True, skip_unreadable=True,
                           grass_cliffs=True, ray_arguments=["--ngio-ray-width", "1"]),
            ["--mode", "object-aware", "--generate-grass", "G", "--ngio-extend-grass-count",
             "--skip-unreadable-grass-models", "--ngio-ray-width", "1", "--ngio-grass-cliffs",
             "@in.txt"])

    def test_improved(self):
        # Improved does not combine with grass cliffs.
        self.assertEqual(
            self.arguments(object_aware=True, improved=True, grass_cliffs=True,
                           footprint_percent=40, trunks=False, visual=False),
            ["--mode", "object-aware", "--generate-grass", "G", "--improved",
             "--improved-footprint", "0.4", "--improved-no-trunks", "--improved-no-visual",
             "@in.txt"])
        self.assertNotIn("--improved-footprint", self.arguments(object_aware=True, improved=True))


if __name__ == "__main__":
    unittest.main()
