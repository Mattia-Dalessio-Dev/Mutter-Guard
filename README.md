# Mutter Guard

An experimental configuration-preservation layer for GNOME Mutter.

Unofficial, experimental and AI-assisted. Not affiliated with GNOME or CachyOS.

## Motivation

Connecting or disconnecting a display can cause Mutter to reconstruct the
entire monitor configuration, unnecessarily changing resolution, refresh
rate, scaling, rotation, positioning and color settings.

Adding a display should add a display.
Removing a display should remove a display.
Existing user-selected settings should remain unchanged wherever possible.

Mutter Guard separates reusable geometry and policy logic from version-specific
source integrations rather than maintaining a permanent full Mutter fork.

## Features

- Preserve existing monitor configurations and disabled displays.
- Additive and subtractive topology reconciliation.
- Relative placement policies for newly connected monitors.
- Move surviving displays only where necessary to maintain valid topology.
- Validate configurations through Mutter's native mechanisms.
- Runtime opt-in and opt-out.
- Native distribution packaging with normal package upgrades retained.

## Validated compatibility

| Component | Version |
|---|---|
| Mutter | 51.2 |
| Upstream revision | 4613adac57f34b58e1c9b7637b81767d86940ad0 |
| Distribution | CachyOS |
| Stock package | 51.2-1 |
| Guard package | 51.2-1.1 |
| GNOME Shell | 51.2 |
| GPU | AMD Radeon RX 7600 |
| Session | Wayland |

The native package retains CachyOS tearing support.

## Live hardware validation

On December 8, 2026, three consecutive virtual monitor connection and
removal cycles succeeded on a running GNOME Wayland desktop.

| Display | Mode | Scale | Orientation |
|---|---|---|---|
| Samsung LC24RG50 | 1920x1080 @ 143.981 Hz | 100% | Landscape |
| Samsung C27F390 | 1920x1080 @ 71.910 Hz | 100% | Portrait |
| iPad Air 4 display | 2360x1640 @ 59.999 Hz | 166.67% | Landscape |

The additional virtual display used the Galaxy S25 Ultra resolution
of 3120x1440 at 60 Hz.

All six topology changes preserved existing modes, refresh rates,
scales, positions, orientation, primary monitor and compared D-Bus
color properties. GNOME Shell retained the same PID. The maintainer
observed no black-screen transition on the primary 144 Hz display.

These results apply only to the tested configuration.

## Structure

- core/: reusable geometry and placement policies.
- compat/: version-specific integrations.
- tools/: source transformation utilities.
- tests/: regression tests.
- packaging/: native distribution packaging.

## Build and install on CachyOS

Experimental compositor modification. Keep a verified stock rollback package
and a working TTY or SSH recovery path before installing.
Inspect the included recipe and patches. The combined patch already includes
the distribution tearing patch: do not apply it twice.

```sh
cd packaging/cachyos/51.2
makepkg --syncdeps
```

On the validated system, installation uses pacman -U with the generated
mutter 51.2-1.1 package, followed by a logout or reboot.
Do not install on an unvalidated Mutter or GNOME Shell version.

Enable the preservation policy:

```sh
mkdir -p ~/.config/mutter-guard
touch ~/.config/mutter-guard/enabled
```

Disable it:

```sh
rm -f ~/.config/mutter-guard/enabled
```

This disables the policy, not the installed custom binary. To revert fully,
install the verified original CachyOS Mutter package and reboot.

Normal package upgrades are not blocked. A newer stock package replaces
the patched version, making the marker inert. Revalidate before reinjecting
on a new version.

## Ubuntu support

Mutter Guard has also been live-validated on Ubuntu 26.04.1 LTS
with Mutter 50.1-0ubuntu2.5 and GNOME Shell 50.1.

| Component | Validated configuration |
|---|---|
| Native package | 50.1-0ubuntu2.5+guard2 |
| GPU | Intel HD Graphics 520 |
| Session | GNOME Wayland |
| Regression suite executions | 35 passed |
| Live virtual monitor hotplug events | 8 successful |
| Compositor restarts during live tests | 0 |

The Ubuntu integration retains distribution-specific patches and
includes a version-specific verification lifecycle correction.

Persistent and dynamic virtual monitors, fractional scaling,
disabled-monitor preservation and explicit DisplayControl
configuration changes were successfully tested.

See [Ubuntu build and validation documentation](packaging/ubuntu/50.1-0ubuntu2.5/README.md)
for build instructions, rollback requirements and known limitations.

## Limitations

Other Mutter versions and distributions require validation.
Physical hotplug, full HDR behavior, touchscreen and pen mappings still
require further hardware testing. Unsupported topologies may fall back
to native Mutter policy.

## License

See LICENSE and NOTICE. Upstream copyright notices remain applicable.
