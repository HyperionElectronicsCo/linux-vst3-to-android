# linux-vst3-to-android

![diagram (1)](assets/diagrams.svg)
![diagram](assets/diagram.svg)

A Termux CLI tool that converts **Linux aarch64 VST3 and CLAP** audio plugins into self-contained, Android-compatible (bionic) plugin bundles for Android DAWs and custom hosts (such as the **Hyperion Electronics Honeydew** fork).

## Features
* **Raw `.so`, `.vst3`, & `.clap` Support:** Accepts raw Linux `aarch64` `.so` binaries (auto-detecting `GetPluginFactory` vs. `clap_entry` to wrap them into proper `.vst3` or `.clap` bundles), existing `.vst3` directory bundles, or `.clap` files.
* **Automatic ELF & Symbol Patching:** Rewrites `glibc` dependencies (`libc.so.6`, `libm.so.6`, `libpthread.so.0`, etc.) to Android `bionic` and strips `GLIBC_2.xx` symbol version tags.
* **Built-In `libglibc_shim.so`:** A C compatibility layer for missing `glibc` exports, with `sysconf` and `sigaction` translation for the plugin. Thread cancellation is not supported (`pthread_cancel` returns `ENOSYS`).
* **Self-Contained `$ORIGIN` Bundling:** Packages `libglibc_shim.so` and Termux dependencies (`freetype`, `fontconfig`, `alsa-lib`, etc.) inside the bundle with `RPATH=$ORIGIN`.
* **Checks:** Runs a load test in Termux and warns about dependencies that are neither bundled nor part of Android. Neither check guarantees that a plugin works inside a host app.

## Installation (Termux)

### Option 1: Termux APT Repository (Recommended)
Automatically installs all dependencies via `pkg`:

    mkdir -p $PREFIX/etc/apt/sources.list.d && echo "deb [trusted=yes] https://hyperionelectronicsco.github.io/linux-vst3-to-android ./" > $PREFIX/etc/apt/sources.list.d/hyperion.list && pkg update && pkg install linux-vst3-to-android -y

### Option 2: Direct `.deb` Install

    curl -LO https://github.com/HyperionElectronicsCo/linux-vst3-to-android/raw/main/docs/pool/main/linux-vst3-to-android_1.3.0_aarch64.deb && pkg install ./linux-vst3-to-android_1.3.0_aarch64.deb -y

### Option 3: Manual Git Install

    git clone https://github.com/HyperionElectronicsCo/linux-vst3-to-android.git
    cd linux-vst3-to-android
    bash install.sh

## Usage
    # Convert a raw Linux aarch64 .so (auto-wraps into .vst3 or .clap bundle)
    linux-vst3-to-android /storage/emulated/0/Download/Polymorph.so /storage/emulated/0/Download/AndroidPlugins

    # Or convert an existing .vst3 bundle (default output: /storage/emulated/0/Download/AndroidPlugins)
    linux-vst3-to-android /storage/emulated/0/Download/Polymorph.vst3

    # Custom output directory
    linux-vst3-to-android /storage/emulated/0/Download/MySynth.clap /storage/emulated/0/Download/Converted

## Output Structure
* **Default (Honeydew), VST3:** `PluginName.vst3/Contents/aarch64-android/PluginName.so`, a single file that carries its libraries and unpacks them next to itself when loaded.
* **Default (Honeydew), CLAP:** `PluginName_android/PluginName.clap`, also a single file.
* **`--bundle`:** the plugin, shim and libraries as separate files (VST3 in `Contents/aarch64-linux/`), for hosts that copy the whole folder.

## Android Host Integration Notes
* **Internal Storage (`noexec`):** Android blocks `dlopen()` on `/storage/emulated/0`. Hosts must copy converted bundles into `context.filesDir` before calling `dlopen()`.
* **DSP vs. GUI:** Audio processing runs natively on Android; X11 plugin GUIs require an X11 bridge (e.g., Termux:X11) or headless host parameter controls.

## Publishing (maintainer)
Bump `VERSION`, then run `bash publish.sh`. To sign the APT repository, set `GPG_KEY=<key id>` first. Users of a signed repo can drop `[trusted=yes]`:

    mkdir -p $PREFIX/etc/apt/keyrings && curl -fsSL https://hyperionelectronicsco.github.io/linux-vst3-to-android/key.asc -o $PREFIX/etc/apt/keyrings/hyperion.asc
    echo "deb [signed-by=$PREFIX/etc/apt/keyrings/hyperion.asc] https://hyperionelectronicsco.github.io/linux-vst3-to-android ./" > $PREFIX/etc/apt/sources.list.d/hyperion.list
