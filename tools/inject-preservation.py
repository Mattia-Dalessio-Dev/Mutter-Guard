#!/usr/bin/env python3

from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
source = root / "workspace/mutter-51.2"
adapter = root / "compat/mutter/51.2"

expected = "4613adac57f34b58e1c9b7637b81767d86940ad0"

actual = subprocess.check_output(
    ["git", "-C", str(source), "rev-parse", "HEAD"],
    text=True,
).strip()

if actual != expected:
    raise SystemExit(f"Unsupported Mutter revision: {actual}")

backends = source / "src/backends"

manager = backends / "meta-monitor-manager.c"
config_manager = backends / "meta-monitor-config-manager.c"
header = backends / "meta-monitor-config-manager.h"

marker = "/* MUTTER_GUARD_PRESERVATION */"

files = {
    manager: manager.read_text(),
    config_manager: config_manager.read_text(),
    header: header.read_text(),
}

def insert_before(text, anchor, addition):
    if text.count(anchor) != 1:
        raise RuntimeError(f"Unexpected anchor: {anchor}")
    return text.replace(anchor, addition + "\n" + anchor, 1)

if all(marker in value for value in files.values()):
    print("Mutter Guard already injected.")
    raise SystemExit(0)

if any(marker in value for value in files.values()):
    raise SystemExit("Partial injection detected; refusing.")

for path, content in files.items():
    original = subprocess.check_output(
        [
            "git", "-C", str(source),
            "show", f"HEAD:{path.relative_to(source)}",
        ],
        text=True,
    )

    if content != original:
        raise SystemExit(f"Unexpected local changes: {path}")

addition = (
    (root / "core/geometry/reconcile.h").read_text()
    + "\n"
    + (root / "core/policy/placement.h").read_text()
    + "\n"
    + (adapter / "preserve-addition.inc").read_text()
)

addition = addition.replace(
    "static MetaMonitorsConfig *\nmutter_guard_create_addition",
    "MetaMonitorsConfig *\nmutter_guard_create_addition",
    1,
)

files[config_manager] = insert_before(
    files[config_manager],
    "typedef enum _MonitorPositioningMode",
    marker + "\n" + addition,
)

files[header] = insert_before(
    files[header],
    "G_DEFINE_AUTOPTR_CLEANUP_FUNC (MetaMonitorConfig,",
    marker + """
MetaMonitorsConfig *
mutter_guard_create_addition (
    MetaMonitorConfigManager *config_manager,
    gboolean activate_new);
""",
) if False else files[header]

# Insert the private declaration before the cleanup macros.
anchor = (
    "G_DEFINE_AUTOPTR_CLEANUP_FUNC "
    "(MetaMonitorConfig, meta_monitor_config_free)"
)

files[header] = insert_before(
    files[header],
    anchor,
    marker + """
MetaMonitorsConfig *
mutter_guard_create_addition (
    MetaMonitorConfigManager *config_manager,
    gboolean activate_new);
""",
)

hook = (adapter / "apply-preservation.inc").read_text()

files[manager] = insert_before(
    files[manager],
    "MetaMonitorsConfig *\nmeta_monitor_manager_ensure_configured (",
    marker + "\n" + hook,
)

anchor = "  use_stored_config = should_use_stored_config (manager);"

files[manager] = insert_before(
    files[manager],
    anchor,
    """  config = mutter_guard_try_addition (manager);
  if (config)
    goto done;
""",
)

for path, content in files.items():
    path.write_text(content)

print("Mutter Guard 51.2 preservation injected.")
