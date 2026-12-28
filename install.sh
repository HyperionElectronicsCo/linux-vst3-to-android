#!/data/data/com.termux/files/usr/bin/bash
set -e
mkdir -p "$HOME/.local/share/linux-vst3-to-android" && cp glibc_shim.c "$HOME/.local/share/linux-vst3-to-android/" && cp linux-vst3-to-android "$PREFIX/bin/linux-vst3-to-android"
chmod +x "$PREFIX/bin/linux-vst3-to-android"
echo "Installed! Run: linux-vst3-to-android <plugin.vst3|plugin.clap>"
