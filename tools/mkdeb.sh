#!/bin/bash
# mkdeb.sh <stage_dir> <output.deb> — minimal dpkg-deb replacement (macOS has ar+tar but no dpkg-deb).
# stage_dir must contain DEBIAN/control (+optional postinst) and the payload dirs (e.g. Applications/).
set -eu
STAGE="$1"; OUT="$2"
[ -f "$STAGE/DEBIAN/control" ] || { echo "no DEBIAN/control in $STAGE"; exit 1; }
chmod 755 "$STAGE/DEBIAN"/*.sh 2>/dev/null || true
chmod 755 "$STAGE/DEBIAN/postinst" 2>/dev/null || true
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
# ustar explicitly: bsdtar's default pax format emits PaxHeader entries that
# iOS-era dpkg's tar reader chokes on.
(cd "$STAGE" && tar --format=ustar -czf "$TMP/control.tar.gz" -C . DEBIAN)
(cd "$STAGE" && tar --format=ustar -czf "$TMP/data.tar.gz" --exclude=DEBIAN -C . .)
printf '2.0\n' > "$TMP/debian-binary"
ar rc "$OUT" "$TMP/debian-binary" "$TMP/control.tar.gz" "$TMP/data.tar.gz"
echo "built $OUT ($(du -h "$OUT" | cut -f1))"
