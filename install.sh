#!/data/data/com.termux/files/usr/bin/bash
set -e
cd "$(dirname "$0")"
pkg install -y clang patchelf binutils python freetype fontconfig alsa-lib libiconv
mkdir -p "$PREFIX/share/linux-vst3-to-android"
cp glibc_shim.c pack_single.py "$PREFIX/share/linux-vst3-to-android/"
cp linux-vst3-to-android "$PREFIX/bin/linux-vst3-to-android"
chmod +x "$PREFIX/bin/linux-vst3-to-android"
echo "Installed! Run: linux-vst3-to-android <plugin.so|plugin.vst3|plugin.clap>"
