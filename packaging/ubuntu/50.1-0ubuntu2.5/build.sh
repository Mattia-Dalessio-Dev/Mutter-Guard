#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
VERSION="50.1-0ubuntu2.5"
GUARD_VERSION="${VERSION}+guard2"

if [[ "$#" -ne 1 ]]; then
    echo "Usage: $0 /path/to/mutter_${VERSION}.dsc"
    exit 1
fi

DSC=$(realpath "$1")
test -f "$DSC"

mkdir -p "$ROOT/workspace"

WORK=$(mktemp -d "$ROOT/workspace/ubuntu-build.XXXXXXXX")

mkdir -p "$WORK/workspace/ubuntu"

cp -a "$ROOT/core" "$ROOT/compat" "$ROOT/tools" "$WORK/"

SRC="$WORK/workspace/ubuntu/mutter-50.1"
ADAPTER="$WORK/compat/mutter/50.1"

echo "=== Extract Ubuntu source ==="

dpkg-source -x "$DSC" "$SRC"

[[ "$(dpkg-parsechangelog -l "$SRC/debian/changelog" -S Version)" \
    == "$VERSION" ]]

echo "=== Apply Mutter Guard ==="

python3 "$WORK/tools/inject-preservation-50.1.py"

echo "=== Verify pristine regression sources ==="

python3 - "$SRC" "$ADAPTER/tests/source-hashes.json" <<'PY'
from pathlib import Path
import hashlib
import json
import sys

src = Path(sys.argv[1])
manifest = json.loads(Path(sys.argv[2]).read_text())

for filename, expected in manifest.items():
    actual = hashlib.sha256(
        (src / filename).read_bytes()
    ).hexdigest()

    if actual != expected:
        raise SystemExit(f"Unexpected source hash: {filename}")

    print(f"PASS: {filename}")
PY

echo "=== Apply dedicated regression patches ==="

for FILE in "$ADAPTER/tests/"*.patch; do
    patch --batch --forward --fuzz=0 \
        -d "$SRC" -p1 < "$FILE"
done

cd "$SRC"

echo "=== Verify build dependencies ==="

dpkg-checkbuilddeps

echo "=== Set package version ==="

DEBFULLNAME="${DEBFULLNAME:-Mutter Guard Builder}" \
DEBEMAIL="${DEBEMAIL:-builder@localhost}" \
dch --newversion "$GUARD_VERSION" \
    "Integrate Mutter Guard preservation and verification lifecycle fixes."

echo "=== Build native Ubuntu packages ==="

DEB_BUILD_OPTIONS="parallel=${JOBS:-4} nocheck" \
    dpkg-buildpackage -b -us -uc

echo "=== Run isolated Guard regression ==="

BUILD="$SRC/obj-$(dpkg-architecture -qDEB_HOST_GNU_TYPE)"

MUTTER_GUARD_TEST_ENABLE=1 \
MUTTER_GUARD_DEDICATED_TEST=1 \
meson test -C "$BUILD" \
    --no-rebuild \
    --print-errorlogs \
    native-virtual-monitor

grep -q 'PASS: Twenty repeated TV connection cycles' \
    "$BUILD/meson-logs/testlog.txt"

echo "=== Runtime packages ==="

find "$(dirname "$SRC")" -maxdepth 1 \
    -type f -name '*.deb' -print

echo "Build workspace: $WORK"
echo "Nothing installed automatically."
