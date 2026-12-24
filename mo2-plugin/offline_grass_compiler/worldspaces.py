"""Choosing the worldspaces to build: scans the load order and shows a toggle for each."""
from __future__ import annotations

import os
import tempfile

from PyQt6.QtCore import Qt
from PyQt6.QtWidgets import (
    QAbstractItemView, QDialog, QHBoxLayout, QHeaderView, QLabel, QLineEdit, QPushButton,
    QTableWidget, QTableWidgetItem, QVBoxLayout, QWidget,
)

from .runner import CompilerRunner, RunResult


class _Number(QTableWidgetItem):
    """Sorts by its number, not its text."""

    def __init__(self, number: int):
        super().__init__(f"{number:,}")
        self.number = number
        self.setTextAlignment(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter)

    def __lt__(self, other) -> bool:
        return self.number < other.number


class WorldspaceDialog(QDialog):
    """After Save, `skipped` has the names turned off, or None to follow NGIO.

    skipped: the choice so far, None to follow NGIO. filter_arguments: the
    compiler options for NGIO's own lists, which mark what NGIO would build."""

    def __init__(self, compiler: str, inputs_lines: list[str], filter_arguments: list[str],
                 skipped: list[str] | None, parent: QWidget | None = None):
        super().__init__(parent)
        self.skipped = skipped
        self._following = skipped is None
        self._ngio: dict[str, bool] = {}  # name -> whether NGIO's settings select it
        self._without_grass = 0
        self.setWindowTitle("Choose worldspaces")
        self.resize(560, 560)
        layout = QVBoxLayout(self)
        self._status = QLabel("Scanning the load order…")
        self._status.setWordWrap(True)
        layout.addWidget(self._status)
        self._search = QLineEdit()
        self._search.setPlaceholderText("Search")
        self._search.textChanged.connect(self._apply_search)
        layout.addWidget(self._search)
        self._table = QTableWidget(0, 3)
        self._table.setHorizontalHeaderLabels(["Worldspace", "Cells with grass", "From"])
        self._table.verticalHeader().hide()
        self._table.setEditTriggers(QAbstractItemView.EditTrigger.NoEditTriggers)
        self._table.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
        self._table.horizontalHeader().setSectionResizeMode(0, QHeaderView.ResizeMode.Stretch)
        self._table.itemChanged.connect(self._on_toggled)
        layout.addWidget(self._table, 1)
        row = QHBoxLayout()
        self._all = QPushButton("All on")
        self._all.setToolTip("Turns on every worldspace shown.")
        self._all.clicked.connect(lambda: self._set_shown(True))
        self._none = QPushButton("All off")
        self._none.setToolTip("Turns off every worldspace shown.")
        self._none.clicked.connect(lambda: self._set_shown(False))
        self._reset = QPushButton("Use NGIO's settings")
        self._reset.setToolTip("Follow Skip- and Only-pregenerate-world-spaces in GrassControl.ini.")
        self._reset.clicked.connect(self._follow_ngio)
        self._save = QPushButton("Save")
        self._save.clicked.connect(self._on_save)
        cancel = QPushButton("Cancel")
        cancel.clicked.connect(self.reject)
        for button in (self._all, self._none, self._reset):
            row.addWidget(button)
        for button in (self._all, self._none, self._reset, self._save, cancel):
            button.setAutoDefault(False)  # Enter in the search field presses none
        row.addStretch(1)
        row.addWidget(self._save)
        row.addWidget(cancel)
        layout.addLayout(row)
        self._set_ready(False)

        # The plugin paths are too long for a Windows command line.
        self._folder = tempfile.TemporaryDirectory(prefix="ogc-worldspaces-",
                                                   ignore_cleanup_errors=True)
        self.finished.connect(lambda _: self._folder.cleanup())
        inputs_file = os.path.join(self._folder.name, "inputs.txt")
        with open(inputs_file, "w", encoding="utf-8", newline="\n") as handle:
            handle.write("".join(a + "\n" for a in inputs_lines))
        self._found: list[dict] = []
        self._runner = CompilerRunner(self)
        self._runner.compiler_event.connect(self._on_event)
        self._runner.finished.connect(self._on_scanned)
        self._runner.start(compiler, ["--list-worldspaces", *filter_arguments, "@" + inputs_file])

    # Scan ---------------------------------------------------------------
    def _on_event(self, event: dict) -> None:
        if event.get("event") == "worldspace-choice" and event.get("editor_id"):
            self._found.append(event)

    def _on_scanned(self, result: RunResult) -> None:
        if result.cancelled:
            return
        if result.exit_code != 0 or result.errors or not self._found:
            self._status.setText("The scan failed: " + (
                "\n".join(result.errors) or f"exit code {result.exit_code}"))
            return
        off = {name.lower() for name in self.skipped or []}
        with_grass = [e for e in self._found if e["grass_cells"]]
        self._without_grass = len(self._found) - len(with_grass)
        self._table.blockSignals(True)
        self._table.setRowCount(len(with_grass))
        for row, event in enumerate(with_grass):
            name = event["editor_id"]
            self._ngio[name] = event["selected"]
            on = event["selected"] if self._following else name.lower() not in off
            item = QTableWidgetItem(name)
            item.setFlags(Qt.ItemFlag.ItemIsEnabled | Qt.ItemFlag.ItemIsSelectable |
                          Qt.ItemFlag.ItemIsUserCheckable)
            item.setCheckState(Qt.CheckState.Checked if on else Qt.CheckState.Unchecked)
            self._table.setItem(row, 0, item)
            self._table.setItem(row, 1, _Number(event["grass_cells"]))
            self._table.setItem(row, 2, QTableWidgetItem(event["form_key"].rsplit(":", 1)[0]))
        self._table.blockSignals(False)
        self._table.setSortingEnabled(True)
        self._table.sortByColumn(1, Qt.SortOrder.DescendingOrder)
        self._table.resizeColumnToContents(1)
        self._table.resizeColumnToContents(2)
        self._set_ready(True)
        self._show_status()

    # Choosing -----------------------------------------------------------
    def _items(self) -> list[QTableWidgetItem]:
        return [self._table.item(row, 0) for row in range(self._table.rowCount())]

    def _set_checks(self, checks: list[tuple[QTableWidgetItem, bool]]) -> None:
        self._table.blockSignals(True)
        for item, on in checks:
            item.setCheckState(Qt.CheckState.Checked if on else Qt.CheckState.Unchecked)
        self._table.blockSignals(False)
        self._show_status()

    def _on_toggled(self, _item) -> None:
        self._following = False
        self._show_status()

    def _set_shown(self, on: bool) -> None:
        self._following = False
        self._set_checks([(item, on) for item in self._items()
                          if not self._table.isRowHidden(item.row())])

    def _follow_ngio(self) -> None:
        self._following = True
        self._set_checks([(item, self._ngio[item.text()]) for item in self._items()])

    def _apply_search(self, text: str) -> None:
        for item in self._items():
            origin = self._table.item(item.row(), 2).text()
            self._table.setRowHidden(item.row(), text.strip().lower() not in
                                     f"{item.text()} {origin}".lower())

    def _set_ready(self, ready: bool) -> None:
        for widget in (self._search, self._table, self._all, self._none, self._reset, self._save):
            widget.setEnabled(ready)

    def _show_status(self) -> None:
        items = self._items()
        on = sum(item.checkState() == Qt.CheckState.Checked for item in items)
        hidden = (f" {self._without_grass} without grass are not listed."
                  if self._without_grass else "")
        self._status.setText(
            f"{on} of {len(items)} worldspaces are built" +
            (", as NGIO's settings say." if self._following else ".") + hidden)
        self._save.setEnabled(on > 0)

    def _on_save(self) -> None:
        if self._following:
            self.skipped = None
        else:
            # Names from mods that are off now stay turned off.
            listed = {item.text().lower() for item in self._items()}
            kept = [name for name in self.skipped or [] if name.lower() not in listed]
            self.skipped = sorted(kept + [item.text() for item in self._items()
                                          if item.checkState() != Qt.CheckState.Checked],
                                  key=str.lower)
        self.accept()

    def done(self, result: int) -> None:
        self._runner.cancel()
        super().done(result)
