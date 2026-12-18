"""Keep the catalog placement adapter outside production collision layers."""

from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
CALL_TOKEN = "BuildNifNativeCapsulePlacementDiagnostic("
ALLOWED_CALLERS = {
    "offline/include/ogc/NifNativeCapsulePlacementDiagnostic.h",
    "offline/src/NifNativeCapsulePlacementDiagnostic.cpp",
    "offline/tools/NifCollisionAssetSelect.cpp",
    "offline/tests/NifCollisionAssetCatalogTests.cpp",
}


class NifCatalogPlacementReachabilityTests(unittest.TestCase):
    def test_only_selector_adapter_and_its_test_call_builder(self):
        callers = set()
        for path in (ROOT / "offline").rglob("*"):
            if not path.is_file() or path.suffix not in {".cpp", ".h", ".cc", ".cxx"}:
                continue
            if CALL_TOKEN in path.read_text(encoding="utf-8"):
                callers.add(path.relative_to(ROOT).as_posix())
        self.assertEqual(callers, ALLOWED_CALLERS)

    def test_no_forbidden_layer_calls_the_adapter(self):
        forbidden_fragments = (
            "/provider/",
            "/compileplan/",
            "/cgid/",
            "/generation/",
            "/gui/",
        )
        for relative in ALLOWED_CALLERS:
            lowered = relative.lower()
            self.assertFalse(any(fragment in lowered for fragment in forbidden_fragments))


if __name__ == "__main__":
    unittest.main()
