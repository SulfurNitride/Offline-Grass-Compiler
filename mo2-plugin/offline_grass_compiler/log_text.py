"""What the window's log says about each compiler event. No Qt and no MO2 here."""
from __future__ import annotations

ISSUES_URL = "https://github.com/SulfurNitride/Offline-Grass-Compiler/issues"

# Grass models a base-game record names but the game never shipped.
_KNOWN_MISSING_MODELS = {
    "meshes/landscape/grass/dlc02volcanicashrocks01.nif": "Dragonborn.esm",
}


def missing_model_text(event) -> str:
    path = str(event.get("model_path", "?"))
    owner = _KNOWN_MISSING_MODELS.get(path.lower().replace("\\", "/"))
    if owner:
        return (f"Skipped {path.rsplit('/', 1)[-1]}: {owner} names a grass model the game "
                "never shipped. The game skips it too; nothing to fix.")
    grass = str(event.get("grass", "?"))
    plugin = grass.split(":", 1)[0]
    return (f"Missing grass model {path} (grass {grass}, from {plugin}). The game skips it "
            "too, so the only effect is no grass of this type; install the mod that "
            "provides the mesh if you expect it.")


# The compiler's steps, in the words the log uses, with what each counts.
_PHASES = {
    "startup": ("Start up", None),
    "scan": ("Read plugins", "plugins"),
    "resolve": ("Resolve load order", None),
    "index-records": ("Index records", None),
    "plan-cells": ("Plan cells", "landscapes"),
    "ngio-schedule": ("NGIO cell load order", "worldspaces"),
    "object-scene-wait": ("Wait for object scene", None),
    "object-settings": ("NGIO settings", None),
    "ngio-radius": ("NGIO capsule radius", None),
    "place-cells": ("Place grass", "cells"),
    "ngio-task-grid": ("NGIO task grid", None),
    "assemble": ("Assemble caches", "cells"),
    "write": ("Write files", "files"),
    "summary": ("Summary", None),
}


def _seconds(value: float) -> str:
    return f"{value:.2f} s" if value < 10 else f"{value:.1f} s"


def unreadable_model_lines(event) -> list[str]:
    # A grass mesh the compiler could not read, skipped on request. Ask for
    # a report: either the file is damaged or the compiler should read it.
    path = str(event.get("model_path", "?"))
    return [
        f"Skipped unreadable grass model {path} (grass {event.get('grass', '?')}): "
        f"{event.get('error', '?')}",
        f"  It comes from {event.get('source', '?')}. That grass type is left out, which is "
        "probably what the game does too.",
        "  Please report it, with this log (Copy log) and the mod's name, at " + ISSUES_URL,
    ]


def phase_lines(event) -> list[str]:
    # The compiler's own timing of each step: how long, how many items and
    # how fast, the slowest item, and which step took longest.
    lines = []
    total = float(event.get("total_seconds") or 0.0)
    lines.append(f"Time by step (compiler {_seconds(total)}):")
    longest = None
    for phase in event.get("phases") or []:
        name = str(phase.get("phase"))
        seconds = float(phase.get("seconds") or 0.0)
        label, unit = _PHASES.get(name, (name, None))
        text = f"  {label}: {_seconds(seconds)}"
        items = int(phase.get("items") or 0)
        if items and unit:
            rate = f", {items / seconds:,.0f}/s" if seconds >= 0.01 else ""
            text += f" \u2013 {items:,} {unit}{rate}"
        slowest = phase.get("slowest") or {}
        if slowest.get("item"):
            text += f"; slowest {slowest['item']} ({_seconds(float(slowest.get('seconds') or 0.0))})"
        parts = phase.get("parts") or []
        if parts:
            text += " [" + ", ".join(
                f"{part.get('name')} {_seconds(float(part.get('seconds') or 0.0))}"
                for part in parts) + "]"
        lines.append(text)
        if longest is None or seconds > longest[1]:
            longest = (label, seconds)
    scene = float(event.get("object_scene_build_seconds") or 0.0)
    if scene > 0:
        lines.append(f"  Object scene (built alongside the steps above): {_seconds(scene)}")
    if longest:
        lines.append(f"Longest step: {longest[0]} ({_seconds(longest[1])}).")
    return lines


def write_tip(event, windows: bool) -> str | None:
    # On Windows, antivirus scanning of each new file is the usual reason
    # writing dominates a build; say what to do about it.
    if not windows:
        return None
    total = float(event.get("total_seconds") or 0.0)
    write = sum(float(p.get("seconds") or 0.0) for p in event.get("phases") or []
                if p.get("phase") == "write")
    if write < 2.0 or write < total / 2:
        return None
    return ("Writing took most of the time. On Windows the likely cause is antivirus "
            "scanning each new file: excluding your MO2 mods folder from Windows "
            "Defender (Windows Security > Virus & threat protection > Manage "
            "settings > Exclusions) can make it much faster.")


_FAILURES = {
    "unsupported-water": "the water height is unknown",
    "missing-worldspace-data-flags": "the worldspace record has no flags (DATA)",
    "destination-exists": "the output folder already has the file",
}


def failed_cells_lines(event) -> list[str]:
    status = str(event.get("status"))
    reason = _FAILURES.get(status, status)
    detail = str(event.get("error") or "")
    if status == "unsupported-water":
        detail = str(event.get("water_status") or detail)
    where = ", ".join(f"({x},{y})" for x, y in event.get("examples") or [])
    cells = event.get("cells", 0)
    return [
        f"Not built: {cells:,} cell{'' if cells == 1 else 's'} in "
        f"{event.get('worldspace_editor_id')}, for example {where}: {reason}"
        + (f" ({detail})" if detail and detail != reason else "") + ".",
        f"  The worldspace is {event.get('worldspace')}; the land comes from "
        f"{event.get('land_plugin')}.",
    ]


def landscape_failure_text(event) -> str:
    return (f"Not built: the land record {event.get('landscape')}"
            + (f" of cell {event['cell']}" if event.get("cell") else "")
            + f": {event.get('error')}.")


def event_lines(event: dict, *, skip_unreadable: bool, windows: bool) -> list[str]:
    """The log lines for one event; none for events the log does not show."""
    kind = event.get("event")
    lines = []
    if kind == "error":
        message = str(event.get("message"))
        lines.append("Error: " + message)
        if message.startswith("grass geometry ") and not skip_unreadable:
            lines.append("To build anyway, tick \u201cSkip grass models the compiler cannot "
                         "read\u201d. Please report the file named above: " + ISSUES_URL)
    elif kind == "unreadable-grass-model":
        lines += unreadable_model_lines(event)
    elif kind == "object-scene":
        lines.append("Collision scene: {} objects, {} models.".format(
            event.get("instances", "?"), event.get("models", "?")))
        if event.get("visual_models"):
            lines.append("Objects without collision: {:,} solid models, {:,} placed.".format(
                event["visual_models"], event.get("visual_instances", 0)))
    elif kind == "object-capsule-radius":
        lines.append(f"NGIO capsule radius: {event.get('radius')} (from {event.get('cell')}).")
    elif kind == "object-settings":
        for warning in event.get("warnings") or []:
            lines.append("NGIO setting skipped, as NGIO skips it: " + str(warning))
        if event.get("grass_cliffs"):
            lines.append(f"Grass cliffs: {event.get('cliff_instances', 0):,} cliff objects.")
        if event.get("ignored_instances"):
            lines.append(f"Ignoring {event['ignored_instances']:,} objects (Ray-cast-ignore-forms).")
    elif kind == "object-aware-summary" and event.get("cliff_relocations"):
        lines.append(f"Moved {event['cliff_relocations']:,} grass placements onto cliffs.")
    elif kind == "missing-grass-model":
        lines.append(missing_model_text(event))
    elif kind == "failed-cells":
        lines += failed_cells_lines(event)
    elif kind == "landscape-failure":
        lines.append(landscape_failure_text(event))
    elif kind == "phase-times":
        lines += phase_lines(event)
        tip = write_tip(event, windows)
        if tip:
            lines.append(tip)
    return lines
