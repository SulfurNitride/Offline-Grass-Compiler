#!/usr/bin/env python3
"""Manager-owned recovery entry point for schema-2 graph readers only."""

from __future__ import annotations

import importlib.util
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("ogc_rnam_graph_snapshot", ROOT / "tools" / "rnam_graph_snapshot.py")
assert SPEC is not None and SPEC.loader is not None
GRAPH = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GRAPH)


if __name__ == "__main__":
    raise SystemExit(GRAPH.graph_recovery_main_from_env())
