#!/usr/bin/env python3

import runpy
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1]
source = root / "workspace/mutter"

revision = subprocess.check_output(
    ["git", "-C", str(source), "rev-parse", "HEAD"],
    text=True,
).strip()

supported = {
    "9134e3a5869ce232bf95b77519005865747ba603": "51.1",
}

if revision not in supported:
    raise SystemExit(f"Unsupported Mutter revision: {revision}")

adapter = root / "compat/mutter" / supported[revision]

module = runpy.run_path(
    str(adapter / "field-preservation.py")
)

module["apply"](source)

print("Mutter Guard injection completed.")
