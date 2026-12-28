#!/data/data/com.termux/files/usr/bin/bash
set -e
cp linux-vst3-to-android "$PREFIX/bin/linux-vst3-to-android"
chmod +x "$PREFIX/bin/linux-vst3-to-android"
echo "Installed! Run: linux-vst3-to-android <plugin.vst3|plugin.clap>"
