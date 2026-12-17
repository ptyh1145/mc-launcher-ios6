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
# dpkg spec: control.tar.gz must contain the control files at the tar ROOT
# (./control, ./postinst) — NOT under a DEBIAN/ subdir (that makes dpkg treat
# the archive as a directory-package and fail with "<deb>/DEBIAN: Is a directory").
(cd "$STAGE/DEBIAN" && tar --format=ustar -czf "$TMP/control.tar.gz" .)
(cd "$STAGE" && tar --format=ustar -czf "$TMP/data.tar.gz" --exclude=DEBIAN -C . .)
printf '2.0\n' > "$TMP/debian-binary"
ar rc "$OUT" "$TMP/debian-binary" "$TMP/control.tar.gz" "$TMP/data.tar.gz"
echo "deb built $OUT ($(du -h "$OUT" | cut -f1)); control members:"; tar -tzf "$TMP/control.tar.gz"
