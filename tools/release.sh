#!/bin/sh
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
version=${1:-$(git describe --tags --always --dirty)}
version=${version#v}
case "$version" in ''|*[!A-Za-z0-9._-]*) echo "Invalid version" >&2; exit 1;; esac
image=${DEVKIT_IMAGE:-ounce-devkit:latest}
docker run --rm --user "$(id -u):$(id -g)" -v "$root":/work -w /work "$image" sh tools/build-matched-suite.sh
mkdir -p "$root/dist"
stage=$(mktemp -d "$root/dist/package-XXXXXX")
trap 'rm -f "$stage/release.zip" "$stage/sd/switch/.overlays/DockPerf.ovl" "$stage/sd/switch/dockperf-ui.nro" "$stage/sd/kaihen/plugins/dockperf/dockperf.nso"; rmdir "$stage/sd/switch/.overlays" "$stage/sd/switch" "$stage/sd/kaihen/plugins/dockperf" "$stage/sd/kaihen/plugins" "$stage/sd/kaihen" "$stage/sd" "$stage"' EXIT
mkdir -p "$stage/sd/kaihen/plugins/dockperf" "$stage/sd/switch/.overlays"
cp backend/build/dockperf.nso "$stage/sd/kaihen/plugins/dockperf/"
cp ui/build/dockperf-ui.nro "$stage/sd/switch/"
cp overlay/DockPerf.ovl "$stage/sd/switch/.overlays/"
zip_path="$root/dist/kaiDockPerf-$version-SD.zip"
(cd "$stage/sd" && zip -qr "$stage/release.zip" kaihen switch)
mv "$stage/release.zip" "$zip_path"
echo "$zip_path"
