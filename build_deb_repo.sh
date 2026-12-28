#!/data/data/com.termux/files/usr/bin/bash
set -e

cd ~/linux-vst3-to-android
pkg install dpkg apt-ftparchive gzip -y

PKG_NAME="linux-vst3-to-android"
VERSION="1.0.0"
ARCH="aarch64"
BUILD_DIR="$HOME/deb_build/${PKG_NAME}_${VERSION}_${ARCH}"

echo "=== 1. Creating Debian Package Layout ==="
rm -rf "$HOME/deb_build"
mkdir -p "$BUILD_DIR/DEBIAN" && chmod 0755 "$BUILD_DIR/DEBIAN"
mkdir -p "$BUILD_DIR/data/data/com.termux/files/usr/bin"
mkdir -p "$BUILD_DIR/data/data/com.termux/files/usr/share/$PKG_NAME"

# Copy executable and shim source into Termux $PREFIX paths
cp linux-vst3-to-android "$BUILD_DIR/data/data/com.termux/files/usr/bin/$PKG_NAME"
cp glibc_shim.c "$BUILD_DIR/data/data/com.termux/files/usr/share/$PKG_NAME/"
chmod 0755 "$BUILD_DIR/data/data/com.termux/files/usr/bin/$PKG_NAME"
chmod 0644 "$BUILD_DIR/data/data/com.termux/files/usr/share/$PKG_NAME/glibc_shim.c"

# Write DEBIAN/control with automatic dependency resolution
cat << 'CEOF' > "$BUILD_DIR/DEBIAN/control"
Package: linux-vst3-to-android
Version: 1.0.0
Architecture: aarch64
Maintainer: Hyperion Electronics <noreply@github.com>
Depends: clang, patchelf, binutils, python, freetype, fontconfig, alsa-lib, libiconv
Section: sound
Priority: optional
Homepage: https://github.com
Description: Convert Linux aarch64 VST3 and CLAP plugins for Android
 A Termux CLI tool that patches Linux aarch64 VST3 and CLAP audio plugins
 to run natively on Android Bionic using a built-in glibc compatibility shim
 and self-contained $ORIGIN library bundling.
CEOF

echo "=== 2. Building .deb Package ==="
mkdir -p docs/pool/main
dpkg-deb --build --root-owner-group "$BUILD_DIR" "docs/pool/main/${PKG_NAME}_${VERSION}_${ARCH}.deb"

echo "=== 3. Generating APT Repository Metadata ==="
cd docs
apt-ftparchive packages pool/main > Packages
gzip -k -f Packages
apt-ftparchive release . > Release
cd ..

echo "=== 4. Pushing APT Repo & .deb to GitHub ==="
git add docs linux-vst3-to-android
git commit -m "Add Termux .deb package and APT repository metadata"
git push

echo "=== Done! Built docs/pool/main/${PKG_NAME}_${VERSION}_${ARCH}.deb ==="
