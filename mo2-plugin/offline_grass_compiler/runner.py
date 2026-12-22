"""Runs offline_compile_plan and reports its events."""
from __future__ import annotations

import json
import os
import time
from dataclasses import dataclass, field

from PyQt6.QtCore import QObject, QProcess, pyqtSignal

from .log_text import ISSUES_URL


def default_compiler_path() -> str:
    name = "offline_compile_plan.exe" if os.name == "nt" else "offline_compile_plan"
    return os.path.join(os.path.dirname(os.path.abspath(__file__)), "bin", name)


@dataclass
class BuildOptions:
    """What the window's settings mean for the compiler."""
    object_aware: bool = False
    improved: bool = False
    extend_grass_count: bool = False
    skip_unreadable: bool = False
    grass_cliffs: bool = False
    ray_arguments: list[str] = field(default_factory=list)
    footprint_percent: int = 25
    trunks: bool = True
    visual: bool = True


def compiler_arguments(options: BuildOptions, grass_folder: str, inputs_file: str) -> list[str]:
    arguments = ["--mode", "object-aware" if options.object_aware else "engine-matching",
                 "--generate-grass", grass_folder]
    if options.extend_grass_count:
        arguments.append("--ngio-extend-grass-count")
    if options.skip_unreadable:
        arguments.append("--skip-unreadable-grass-models")
    if options.object_aware:
        arguments += options.ray_arguments
        if options.improved:
            arguments.append("--improved")
            if options.footprint_percent != 25:
                arguments += ["--improved-footprint", repr(options.footprint_percent / 100.0)]
            if not options.trunks:
                arguments.append("--improved-no-trunks")
            if not options.visual:
                arguments.append("--improved-no-visual")
        elif options.grass_cliffs:
            arguments.append("--ngio-grass-cliffs")
    arguments.append("@" + inputs_file)
    return arguments


@dataclass
class RunResult:
    ok: bool
    cancelled: bool
    exit_code: int
    errors: list[str]
    files: int
    seconds: float


class CompilerRunner(QObject):
    """One compiler process at a time. `finished` comes once per start, also
    when the program could not be started."""

    compiler_event = pyqtSignal(object)  # one compiler event, a dict
    message = pyqtSignal(str)            # stderr text, or why it did not start
    finished = pyqtSignal(object)        # RunResult

    def __init__(self, parent: QObject | None = None):
        super().__init__(parent)
        self._process: QProcess | None = None

    @property
    def running(self) -> bool:
        return self._process is not None

    def start(self, compiler: str, arguments: list[str]) -> None:
        self._buffer = b""
        self._errors: list[str] = []
        self._complete: dict = {}
        self._not_built = 0
        self._cancelled = False
        self._started = time.monotonic()
        self._process = QProcess(self)
        self._process.setProgram(compiler)
        self._process.setArguments(arguments)
        self._process.readyReadStandardOutput.connect(self._read_output)
        self._process.readyReadStandardError.connect(self._read_errors)
        self._process.finished.connect(self._on_finished)
        self._process.errorOccurred.connect(self._on_error)
        self._process.start()

    def cancel(self) -> None:
        if self._process is not None:
            self._cancelled = True
            self._process.kill()

    def _read_errors(self) -> None:
        text = bytes(self._process.readAllStandardError()).decode("utf-8", "replace").strip()
        if text:
            self.message.emit(text)

    def _read_output(self) -> None:
        self._buffer += bytes(self._process.readAllStandardOutput())
        *lines, self._buffer = self._buffer.split(b"\n")
        for line in lines:
            # Cell events are many and the window does not use them.
            if b'"event":"cell"' in line or not line.strip():
                continue
            try:
                event = json.loads(line)
            except ValueError:
                continue
            kind = event.get("event")
            if kind == "error":
                self._errors.append(str(event.get("message")))
            elif kind == "failed-cells":
                self._not_built += int(event.get("cells") or 0)
            elif kind == "landscape-failure":
                self._not_built += 1
            elif kind == "complete":
                self._complete = event
            self.compiler_event.emit(event)

    def _on_error(self, error) -> None:
        if error == QProcess.ProcessError.FailedToStart:
            self.message.emit("The compiler could not be started.")
            self._on_finished(-1, QProcess.ExitStatus.CrashExit)

    def _on_finished(self, exit_code: int, exit_status) -> None:
        if self._process is None:
            return
        self._read_output()
        self._process = None
        ok = (not self._cancelled and exit_status == QProcess.ExitStatus.NormalExit
              and exit_code == 0 and not self._errors
              and self._complete.get("files_failed", 1) == 0)
        if not ok and not self._errors and self._not_built:
            self._errors.append(
                f"{self._not_built:,} cell(s) could not be built. The log says which and why "
                "(lines starting with \u201cNot built\u201d). Please report it with the log "
                "(Copy log): " + ISSUES_URL)
        self.finished.emit(RunResult(
            ok, self._cancelled, exit_code, self._errors,
            self._complete.get("files_published", 0), time.monotonic() - self._started))
