#!/usr/bin/env python3

from pathlib import Path
import subprocess
import hashlib
import json

root = Path(__file__).resolve().parents[1]
source = root / "workspace/ubuntu/mutter-50.1"
adapter = root / "compat/mutter/50.1"
backends = source / "src/backends"
backup = root / "workspace/ubuntu/pristine-backends"

version = subprocess.check_output([
    "dpkg-parsechangelog",
    "-l", str(source / "debian/changelog"),
    "-S", "Version",
], text=True).strip()

if version != "50.1-0ubuntu2.5":
    raise SystemExit(f"Unsupported Ubuntu revision: {version}")

manifest = json.loads(
    (root / "compat/distributions/ubuntu" / version
     / "source-hashes.json").read_text()
)

backup.mkdir(parents=True, exist_ok=True)

for name, checksum in manifest.items():
    path = backup / name

    if not path.exists():
        data = (backends / name).read_bytes()

        if hashlib.sha256(data).hexdigest() != checksum:
            raise SystemExit(f"Unsupported source contents: {name}")

        path.write_bytes(data)

files = {}

for name, checksum in manifest.items():
    data = (backup / name).read_bytes()

    if hashlib.sha256(data).hexdigest() != checksum:
        raise SystemExit(f"Source checksum mismatch: {name}")

    files[name] = data.decode()

def replace(name, old, new):
    text = files[name]

    if text.count(old) != 1:
        raise SystemExit(f"Unexpected source anchor in {name}: {old}")

    files[name] = text.replace(old, new, 1)

def insert(name, anchor, addition):
    replace(name, anchor, addition + "\n" + anchor)

marker = "/* MUTTER_GUARD_PRESERVATION */"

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

insert(
    "meta-monitor-config-manager.c",
    "typedef enum _MonitorPositioningMode",
    marker + "\n" + addition,
)

insert(
    "meta-monitor-config-manager.h",
    "G_DEFINE_AUTOPTR_CLEANUP_FUNC (MetaMonitorConfig, meta_monitor_config_free)",
    marker + """
MetaMonitorsConfig *
mutter_guard_create_addition (
    MetaMonitorConfigManager *config_manager,
    gboolean activate_new);
""",
)

insert(
    "meta-monitor-manager.c",
    "MetaMonitorsConfig *\nmeta_monitor_manager_ensure_configured (",
    marker + "\n" + (adapter / "apply-preservation.inc").read_text(),
)

insert(
    "meta-monitor-manager.c",
    "  use_stored_config = should_use_stored_config (manager);",
    """  config = mutter_guard_try_addition (manager);
  if (config)
    goto done;
""",
)

replace(
    "meta-monitor-config-utils.c",
    ".max_bpc = monitor_config->max_bpc\n",
    """.max_bpc = monitor_config->max_bpc,
    .rgb_range = monitor_config->rgb_range,
    .color_mode = monitor_config->color_mode
""",
)

replace(
    "meta-monitor-manager.c",
    """  if (!manager_class->apply_monitors_config (manager, config, method, error))
    return FALSE;
""",
    """  if (!manager_class->apply_monitors_config (manager, config, method, error))
    return FALSE;

  /*
   * MUTTER_GUARD_VERIFY_NO_LIVE_MUTATION
   *
   * Verification does not establish the candidate's
   * logical monitors. Do not update live monitor
   * state until the configuration is actually applied.
   */
  if (method == META_MONITORS_CONFIG_METHOD_VERIFY)
    return TRUE;
""",
)

for name, content in files.items():
    path = backends / name
    current = path.read_text()
    original = (backup / name).read_text()

    if current not in (original, content):
        raise SystemExit(f"Unexpected local modifications: {path}")

for name, content in files.items():
    (backends / name).write_text(content)
    print(f"PASS: {name}")

print("Mutter Guard 50.1 injected successfully.")
