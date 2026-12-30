#!/usr/bin/env python3
"""Pack a converted plugin and its libraries into ONE loadable file.

Honeydew copies only the main module into its cache before dlopen, so the module
carries its libraries and unpacks them next to itself on first load.

usage: pack_single.py vst3|clap LIB_DIR MAIN_MODULE OUTPUT
"""
import glob, hashlib, os, re, subprocess, sys, tempfile


def needed(path):
    out = subprocess.check_output(["readelf", "-d", path], text=True)
    return re.findall(r"\(NEEDED\).*\[(.*?)\]", out)


def ordered(libs):
    """Dependencies first."""
    seen, order = set(), []

    def visit(name):
        if name in seen or name not in libs:
            return
        seen.add(name)
        for dep in needed(libs[name]):
            visit(dep)
        order.append(name)

    for name in sorted(libs):
        visit(name)
    return order


HEAD = r'''
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __ANDROID__
#include <android/log.h>
#define LOG(...) __android_log_print(ANDROID_LOG_ERROR, "vst3wrap", __VA_ARGS__)
#else
#define LOG(...) (fprintf(stderr, __VA_ARGS__), fputc('\n', stderr))
#endif
#define EXPORT __attribute__((visibility("default")))
typedef struct { const char *name; const unsigned char *start, *end; } Lib;
'''

LOADER = r'''
static void *real_handle;
static pthread_once_t once = PTHREAD_ONCE_INIT;

static bool extract(const char *path, const Lib *lib) {
    size_t len = (size_t)(lib->end - lib->start);
    struct stat st;
    if (stat(path, &st) == 0 && (size_t)st.st_size == len) return true;
    char tmp[1200];
    snprintf(tmp, sizeof(tmp), "%s.%d.tmp", path, (int)getpid());
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = fwrite(lib->start, 1, len, f) == len;
    ok = (fclose(f) == 0) && ok;
    if (ok) ok = chmod(tmp, 0700) == 0 && rename(tmp, path) == 0;
    if (!ok) unlink(tmp);
    return ok;
}

static void load(void) {
    Dl_info info;
    if (!dladdr((void *)load, &info) || !info.dli_fname) { LOG("cannot find own path"); return; }
    char dir[900], path[1100];
    snprintf(dir, sizeof(dir), "%s", info.dli_fname);
    char *slash = strrchr(dir, '/');
    if (!slash) { LOG("no folder in %s", dir); return; }
    /* The folder is named by content hash, so a rebuild never reuses old files. */
    snprintf(slash, sizeof(dir) - (size_t)(slash - dir), "/vst3wrap-%s", BUILD_ID);
    mkdir(dir, 0700);
    for (const Lib *l = libs; l->name; l++) {
        snprintf(path, sizeof(path), "%s/%s", dir, l->name);
        if (!extract(path, l)) { LOG("cannot write %s", path); return; }
    }
    snprintf(path, sizeof(path), "%s/fonts.conf", dir);
    FILE *fc = fopen(path, "w");
    if (fc) {
        fprintf(fc, "<fontconfig><dir>/system/fonts</dir><cachedir>%s</cachedir></fontconfig>", dir);
        fclose(fc);
        setenv("FONTCONFIG_FILE", path, 0);
    }
    for (const Lib *l = libs; l->name; l++) {
        snprintf(path, sizeof(path), "%s/%s", dir, l->name);
        void *h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!h) { LOG("dlopen %s: %s", l->name, dlerror()); return; }
        if (strcmp(l->name, MAIN_NAME) == 0) real_handle = h;
    }
}

static void *real_symbol(const char *name) {
    pthread_once(&once, load);
    return real_handle ? dlsym(real_handle, name) : NULL;
}
'''

VST3 = r'''
EXPORT bool ModuleEntry(void *unused) {
    (void)unused;
    bool (*f)(void *) = (bool (*)(void *))real_symbol("ModuleEntry");
    if (!real_handle) return false;
    return f ? f(real_handle) : true;
}
EXPORT bool ModuleExit(void) {
    bool (*f)(void) = (bool (*)(void))real_symbol("ModuleExit");
    return f ? f() : true;
}
EXPORT void *GetPluginFactory(void) {
    void *(*f)(void) = (void *(*)(void))real_symbol("GetPluginFactory");
    return f ? f() : NULL;
}
'''

CLAP = r'''
typedef struct {
    struct { uint32_t major, minor, revision; } version;
    bool (*init)(const char *);
    void (*deinit)(void);
    const void *(*get_factory)(const char *);
} Entry;

static const Entry *real_entry(void) { return (const Entry *)real_symbol("clap_entry"); }
static bool w_init(const char *p) { const Entry *e = real_entry(); return e && e->init(p); }
static void w_deinit(void) { const Entry *e = real_entry(); if (e) e->deinit(); }
static const void *w_factory(const char *id) { const Entry *e = real_entry(); return e ? e->get_factory(id) : NULL; }
EXPORT const Entry clap_entry = { {1, 0, 0}, w_init, w_deinit, w_factory };
'''


def main():
    kind, lib_dir, main_module, output = sys.argv[1:5]
    libs = {os.path.basename(p): p for p in glob.glob(os.path.join(lib_dir, "*.so*"))}
    main_name = os.path.basename(main_module)
    libs.pop(main_name, None)
    main_name = "plugin.real.so"
    libs[main_name] = main_module
    names = ordered(libs)

    digest = hashlib.sha256()
    for name in names:
        with open(libs[name], "rb") as f:
            data = f.read()
        digest.update(f"{name}:{len(data)}:".encode() + data)

    src = [HEAD, f'#define BUILD_ID "{digest.hexdigest()[:16]}"\n#define MAIN_NAME "{main_name}"\n']
    for i, name in enumerate(names):
        path = os.path.abspath(libs[name])
        src.append(
            f'__asm__(".pushsection .rodata\\n.balign 16\\n"\n'
            f'        "blob{i}:\\n.incbin \\"{path}\\"\\nblob{i}_end:\\n.popsection\\n");\n'
            f"extern const unsigned char blob{i}[] __attribute__((visibility(\"hidden\")));\n"
            f"extern const unsigned char blob{i}_end[] __attribute__((visibility(\"hidden\")));\n"
        )
    table = "".join(f'    {{"{n}", blob{i}, blob{i}_end}},\n' for i, n in enumerate(names))
    src.append("static const Lib libs[] = {\n" + table + "    {0, 0, 0}\n};\n")
    src += [LOADER, {"vst3": VST3, "clap": CLAP}[kind]]

    with tempfile.TemporaryDirectory() as tmp:
        c_file = os.path.join(tmp, "wrapper.c")
        with open(c_file, "w") as f:
            f.write("".join(src))
        cmd = [os.environ.get("CC", "clang"), "-shared", "-fPIC", "-O2", c_file, "-o", output, "-ldl", "-pthread"]
        if "ANDROID_ROOT" in os.environ:
            cmd.append("-llog")
        subprocess.check_call(cmd)


if __name__ == "__main__":
    main()
