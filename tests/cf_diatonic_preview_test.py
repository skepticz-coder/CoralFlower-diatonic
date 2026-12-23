# SPDX-License-Identifier: GPL-3.0-only
"""Check the actual WASM panel-script dumps, independently of LCD screenshots."""
import re
import sys
from pathlib import Path

text = Path(sys.argv[1]).read_text()
rows = re.findall(r"^\s*chord: \S+ sounding (\d) single (\d) buttons \S+ notes([\d ]*)", text, re.M)
assert len(rows) == 5, rows
expected = [(0, 4, 7), (2, 5, 9), (2, 6, 9), (2, 5, 9)]
for i, pcs in enumerate(expected):
    sounding, single, notes = rows[i]
    actual = tuple(int(n) % 12 for n in notes.split())
    assert sounding == "1" and single == "0" and actual == pcs, (i, rows[i], pcs)
assert rows[-1][0] == "0", rows[-1]
print("Diatonic WASM panel: C, Dm, D major, Dm and silence PASS")
