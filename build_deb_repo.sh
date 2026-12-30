#!/data/data/com.termux/files/usr/bin/bash
# Builds the .deb and APT metadata into docs/. Does not touch git.
set -e
cd "$(dirname "$0")"

PKG_NAME="linux-vst3-to-android"
VERSION="$(tr -d '[:space:]' < VERSION)"
ARCH="aarch64"
DEB="docs/pool/main/${PKG_NAME}_${VERSION}_${ARCH}.deb"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
ROOT="$TMP/root"
USR="$ROOT/data/data/com.termux/files/usr"

mkdir -p "$ROOT/DEBIAN" "$USR/bin" "$USR/share/$PKG_NAME" docs/pool/main
cp linux-vst3-to-android "$USR/bin/"
cp glibc_shim.c pack_single.py "$USR/share/$PKG_NAME/"
chmod 0755 "$ROOT/DEBIAN" "$USR/bin/$PKG_NAME"
chmod 0644 "$USR/share/$PKG_NAME/glibc_shim.c" "$USR/share/$PKG_NAME/pack_single.py"

cat > "$ROOT/DEBIAN/control" << CEOF
Package: $PKG_NAME
Version: $VERSION
Architecture: $ARCH
Maintainer: Hyperion Electronics <noreply@github.com>
Depends: clang, patchelf (>= 0.18), binutils, python, freetype, fontconfig, alsa-lib, libiconv
Section: sound
Priority: optional
Homepage: https://github.com/HyperionElectronicsCo/$PKG_NAME
Description: Convert Linux aarch64 VST3 and CLAP plugins for Android
 A Termux CLI tool that patches Linux aarch64 VST3 and CLAP audio plugins
 to run on Android Bionic using a glibc compatibility shim
 and self-contained \$ORIGIN library bundling.
CEOF

if [ -e "$DEB" ]; then
    # Never replace a published version with different contents.
    dpkg-deb -R "$DEB" "$TMP/old"
    if ! diff -r "$ROOT" "$TMP/old" >/dev/null; then
        echo "ERROR: $DEB already exists with different contents. Bump VERSION."
        exit 1
    fi
    echo "$DEB is unchanged"
else
    dpkg-deb --build --root-owner-group "$ROOT" "$DEB"
fi

cd docs
touch .nojekyll
apt-ftparchive packages pool/main > Packages
gzip -9 -n -k -f Packages
rm -f Release InRelease Release.gpg
# Write outside docs/ first so Release does not list itself.
apt-ftparchive -o APT::FTPArchive::Release::Origin=HyperionElectronics release . > "$TMP/Release"
cp "$TMP/Release" Release

if [ -n "$GPG_KEY" ]; then
    gpg --local-user "$GPG_KEY" --clearsign -o InRelease Release
    gpg --local-user "$GPG_KEY" -abs -o Release.gpg Release
    gpg --armor --export "$GPG_KEY" > key.asc
fi
echo "Built $DEB"
