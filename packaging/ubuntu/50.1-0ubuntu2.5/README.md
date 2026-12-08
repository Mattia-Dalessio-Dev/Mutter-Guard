# Ubuntu Mutter 50.1

## Supported revision

- Distribution: Ubuntu 26.04.1 LTS
- Original Mutter: 50.1-0ubuntu2.5
- Validated Guard package: 50.1-0ubuntu2.5+guard2
- GNOME Shell: 50.1-0ubuntu1.4

Other revisions must be independently validated.

## Build

Obtain the exact Ubuntu source package through a trusted Ubuntu
source repository, including its DSC and referenced source archives.

Enable the appropriate deb-src repository and install the build
dependencies for Mutter.

Run:

    ./packaging/ubuntu/50.1-0ubuntu2.5/build.sh /path/to/mutter_50.1-0ubuntu2.5.dsc

The script validates the distribution revision and expected source
hashes, applies Guard and regression-test modifications, builds
native Debian packages, and runs the dedicated regression test.

The package build skips the default test phase. Developers should
also run the relevant upstream regressions independently.

No packages are installed automatically.

## Deployment

Keep the original versions of these packages available offline:

- libmutter-18-0
- gir1.2-mutter-18
- mutter-common
- mutter-common-bin

Validate package dependencies, exported symbols, SONAMEs and
package contents before installation.

Keep a working TTY or SSH recovery path.

Enable Guard for the current user:

    mkdir -p ~/.config/mutter-guard
    touch ~/.config/mutter-guard/enabled

Disable the preservation policy:

    rm -f ~/.config/mutter-guard/enabled

Disabling the policy does not remove the patched binaries.

To restore stock Mutter, reinstall the four matching original Ubuntu
packages together and reboot.

Do not hold Mutter packages indefinitely. New distribution updates
must remain available, and Guard must be revalidated before porting
to another revision.

## Validation

Validated on December 8, 2026:

- HP EliteBook 840 G3
- Intel HD Graphics 520, i915
- GNOME Wayland
- 35 successful regression-suite executions
- 20 repeated simulated virtual TV connection cycles
- Four successful live virtual TV connection/removal cycles
- Existing monitor positions and fractional scaling preserved
- Intentionally disabled persistent monitors remained disabled
- Explicit DisplayControl configuration changes accepted
- GNOME Shell process remained unchanged during live tests

The original distribution source was re-extracted and the four
modified production files and two modified regression files were
reproduced byte-for-byte.

The local DSC signing key was unavailable during that extraction;
the expected source hashes matched.

## Known limitations

Nonfatal logical-monitor index and workspace assertions were observed
during explicit transitions from three active displays to one.

An A/B test produced eight identical assertions with the Guard
policy enabled and disabled. This indicates independence from the
enabled preservation policy, but does not conclusively exclude other
patched source changes.

Physical external-monitor hotplug and other hardware configurations
require additional validation.

This is experimental compositor software.
