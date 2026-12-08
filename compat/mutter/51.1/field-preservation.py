"""Preserve all monitor configuration fields during cloning."""

from pathlib import Path


def apply(source: Path):
    path = (
        source
        / "src/backends/meta-monitor-config-utils.c"
    )

    text = path.read_text()

    old = """    .max_bpc = monitor_config->max_bpc
"""

    new = """    .max_bpc = monitor_config->max_bpc,
    .rgb_range = monitor_config->rgb_range,
    .color_mode = monitor_config->color_mode
"""

    if new in text:
        print("Field preservation already injected.")
        return

    if text.count(old) != 1:
        raise RuntimeError("Unsupported configuration copy implementation")

    path.write_text(text.replace(old, new, 1))

    print("Injected RGB range and colour mode preservation.")
