#define _GNU_SOURCE
#include <dlfcn.h>
#include <wchar.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <stdarg.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/auxv.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <errno.h>
#include <ctype.h>
#include <wctype.h>
#include <locale.h>
#include <langinfo.h>
#include <math.h>
#include <signal.h>
#include <time.h>
#include <iconv.h>

#undef bcmp
#undef bcopy
#undef bzero
#undef index
#undef rindex

// --- 1. Legacy BSD memory/string functions ---
int bcmp(const void *s1, const void *s2, size_t n) { return memcmp(s1, s2, n); }
void bcopy(const void *src, void *dest, size_t n) { memmove(dest, src, n); }
void bzero(void *s, size_t n) { memset(s, 0, n); }
char *index(const char *s, int c) { return strchr(s, c); }
char *rindex(const char *s, int c) { return strrchr(s, c); }
char *stpcpy(char *dest, const char *src) {
    size_t len = strlen(src);
    return (char *)memcpy(dest, src, len + 1) + len;
}
void *mempcpy(void *dest, const void *src, size_t n) {
    return (char *)memcpy(dest, src, n) + n;
}
void explicit_bzero(void *s, size_t n) {
    volatile unsigned char *p = (volatile unsigned char *)s;
    while (n--) *p++ = 0;
}

// --- 2. GLIBC fortified (*_chk) wrappers ---
void *__memcpy_chk(void *dest, const void *src, size_t len, size_t destlen) { return memcpy(dest, src, len); }
void *__memmove_chk(void *dest, const void *src, size_t len, size_t destlen) { return memmove(dest, src, len); }
void *__memset_chk(void *dest, int c, size_t len, size_t destlen) { return memset(dest, c, len); }
char *__strcpy_chk(char *dest, const char *src, size_t destlen) { return strcpy(dest, src); }
char *__strncpy_chk(char *dest, const char *src, size_t len, size_t destlen) { return strncpy(dest, src, len); }
char *__strcat_chk(char *dest, const char *src, size_t destlen) { return strcat(dest, src); }
int __sprintf_chk(char *str, int flag, size_t strlen, const char *format, ...) {
    va_list ap; va_start(ap, format); int r = vsprintf(str, format, ap); va_end(ap); return r;
}
int __snprintf_chk(char *str, size_t maxlen, int flag, size_t strlen, const char *format, ...) {
    va_list ap; va_start(ap, format); int r = vsnprintf(str, maxlen, format, ap); va_end(ap); return r;
}
int __vsprintf_chk(char *str, int flag, size_t strlen, const char *format, va_list ap) { return vsprintf(str, format, ap); }
int __vsnprintf_chk(char *str, size_t maxlen, int flag, size_t strlen, const char *format, va_list ap) { return vsnprintf(str, maxlen, format, ap); }
int __fprintf_chk(FILE *stream, int flag, const char *format, ...) {
    va_list ap; va_start(ap, format); int r = vfprintf(stream, format, ap); va_end(ap); return r;
}
int __printf_chk(int flag, const char *format, ...) {
    va_list ap; va_start(ap, format); int r = vprintf(format, ap); va_end(ap); return r;
}

// --- 3. ISO C99 scanf/sscanf & internal strto* wrappers ---
int __isoc99_sscanf(const char *str, const char *format, ...) {
    va_list ap; va_start(ap, format); int r = vsscanf(str, format, ap); va_end(ap); return r;
}
int __isoc99_vsscanf(const char *str, const char *format, va_list ap) { return vsscanf(str, format, ap); }
int __isoc99_fscanf(FILE *stream, const char *format, ...) {
    va_list ap; va_start(ap, format); int r = vfscanf(stream, format, ap); va_end(ap); return r;
}
int __isoc99_vfscanf(FILE *stream, const char *format, va_list ap) { return vfscanf(stream, format, ap); }
int __isoc99_scanf(const char *format, ...) {
    va_list ap; va_start(ap, format); int r = vscanf(format, ap); va_end(ap); return r;
}
unsigned long int __strtoul_internal(const char *nptr, char **endptr, int base, int group) { return strtoul(nptr, endptr, base); }
long int __strtol_internal(const char *nptr, char **endptr, int base, int group) { return strtol(nptr, endptr, base); }
double __strtod_internal(const char *nptr, char **endptr, int group) { return strtod(nptr, endptr); }
float __strtof_internal(const char *nptr, char **endptr, int group) { return strtof(nptr, endptr); }

// --- 4. Runtime, pthread, stat, auxv, math, IPC ---
int __register_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void), void *dso_handle) {
    return pthread_atfork(prepare, parent, child);
}
const char *gnu_get_libc_version(void) { return "2.34"; }
int backtrace(void **buffer, int size) { return 0; }
char **backtrace_symbols(void *const *buffer, int size) { return NULL; }
void backtrace_symbols_fd(void *const *buffer, int size, int fd) {}
int *__errno_location(void) { return __errno(); }
int __xstat(int ver, const char *path, struct stat *stat_buf) { return stat(path, stat_buf); }
int __lxstat(int ver, const char *path, struct stat *stat_buf) { return lstat(path, stat_buf); }
int __fxstat(int ver, int fildes, struct stat *stat_buf) { return fstat(fildes, stat_buf); }
int __xstat64(int ver, const char *path, struct stat *stat_buf) { return stat(path, stat_buf); }
int __lxstat64(int ver, const char *path, struct stat *stat_buf) { return lstat(path, stat_buf); }
int __fxstat64(int ver, int fildes, struct stat *stat_buf) { return fstat(fildes, stat_buf); }
/* Bionic has no thread cancellation. Report the failure instead of claiming success. */
int pthread_cancel(pthread_t thread) {
    fprintf(stderr, "glibc_shim: pthread_cancel is not supported on Android\n");
    return ENOSYS;
}
int pthread_setcancelstate(int state, int *oldstate) { if (oldstate) *oldstate = 0; return 0; }
int pthread_setcanceltype(int type, int *oldtype) { if (oldtype) *oldtype = 0; return 0; }
int pthread_setaffinity_np(pthread_t thread, size_t cpusetsize, const void *cpuset) { return 0; }
int pthread_mutexattr_setprotocol(pthread_mutexattr_t *attr, int protocol) { return 0; }
int pthread_attr_setinheritsched(pthread_attr_t *attr, int inheritsched) { return 0; }
unsigned long __getauxval(unsigned long type) { return getauxval(type); }
int getifaddrs(void **ifap) { if (ifap) *ifap = NULL; return -1; }
void freeifaddrs(void *ifa) {}
void *aligned_alloc(size_t alignment, size_t size) {
    void *ptr = NULL; return (posix_memalign(&ptr, alignment, size) == 0) ? ptr : NULL;
}
int get_nprocs(void) { return (int)sysconf(_SC_NPROCESSORS_ONLN); }
int get_nprocs_conf(void) { return (int)sysconf(_SC_NPROCESSORS_CONF); }
char *secure_getenv(const char *name) { return getenv(name); }
char *__secure_getenv(const char *name) { return getenv(name); }
char *gettext(const char *msgid) { return (char *)msgid; }
char *dgettext(const char *domainname, const char *msgid) { return (char *)msgid; }
char *bind_textdomain_codeset(const char *domainname, const char *codeset) { return (char *)codeset; }
int shmget(key_t key, size_t size, int shmflg) { errno = ENOSYS; return -1; }
void *shmat(int shmid, const void *shmaddr, int shmflg) { errno = ENOSYS; return (void *)-1; }
int shmdt(const void *shmaddr) { errno = ENOSYS; return -1; }
int shmctl(int shmid, int cmd, struct shmid_ds *buf) { errno = ENOSYS; return -1; }
void __assert_fail(const char *assertion, const char *file, unsigned int line, const char *function) {
    fprintf(stderr, "Assertion failed: %s (%s:%u: %s)\n", assertion, file, line, function);
    abort();
}
double __exp_finite(double x) { return exp(x); }
float __expf_finite(float x) { return expf(x); }
double __log_finite(double x) { return log(x); }
float __logf_finite(float x) { return logf(x); }
double __log10_finite(double x) { return log10(x); }
float __log10f_finite(float x) { return log10f(x); }
double __pow_finite(double x, double y) { return pow(x, y); }
float __powf_finite(float x, float y) { return powf(x, y); }

// --- 5. Safe Ctype & Locale Layer (Never passes dummy locale_t into Bionic!) ---
static unsigned short ctype_b_table[384];
static int ctype_tolower_table[384];
static int ctype_toupper_table[384];
static int ctype_init_done = 0;

static void init_ctype_tables(void) {
    if (ctype_init_done) return;
    for (int i = -128; i < 256; i++) {
        int idx = i + 128;
        ctype_tolower_table[idx] = (i >= 'A' && i <= 'Z') ? (i + 32) : i;
        ctype_toupper_table[idx] = (i >= 'a' && i <= 'z') ? (i - 32) : i;
        unsigned short flags = 0;
        if (i >= 0) {
            if (isupper(i)) flags |= 0x0100;
            if (islower(i)) flags |= 0x0200;
            if (isalpha(i)) flags |= 0x0400;
            if (isdigit(i)) flags |= 0x0800;
            if (isxdigit(i)) flags |= 0x1000;
            if (isspace(i)) flags |= 0x2000;
            if (isprint(i)) flags |= 0x4000;
            if (isgraph(i)) flags |= 0x8000;
            if (isblank(i)) flags |= 0x0001;
            if (iscntrl(i)) flags |= 0x0002;
            if (ispunct(i)) flags |= 0x0004;
            if (isalnum(i)) flags |= 0x0008;
        }
        ctype_b_table[idx] = flags;
    }
    ctype_init_done = 1;
}

const unsigned short **__ctype_b_loc(void) { init_ctype_tables(); static const unsigned short *p; p = &ctype_b_table[128]; return &p; }
const int **__ctype_tolower_loc(void) { init_ctype_tables(); static const int *p; p = &ctype_tolower_table[128]; return &p; }
const int **__ctype_toupper_loc(void) { init_ctype_tables(); static const int *p; p = &ctype_toupper_table[128]; return &p; }
size_t __ctype_get_mb_cur_max(void) { return 4; }

// Dummy opaque struct for safe locale_t pointer
static struct { int dummy; } fake_c_locale;
#define FAKE_LOCALE ((locale_t)&fake_c_locale)

locale_t __newlocale(int mask, const char *locale, locale_t base) { return FAKE_LOCALE; }
locale_t newlocale(int mask, const char *locale, locale_t base) { return FAKE_LOCALE; }
locale_t __duplocale(locale_t locobj) { return FAKE_LOCALE; }
locale_t duplocale(locale_t locobj) { return FAKE_LOCALE; }
void __freelocale(locale_t locobj) {}
void freelocale(locale_t locobj) {}
locale_t __uselocale(locale_t newloc) { return FAKE_LOCALE; }
locale_t uselocale(locale_t newloc) { return FAKE_LOCALE; }
char *__nl_langinfo_l(nl_item item, locale_t locale) { return nl_langinfo(item); }
int __strcoll_l(const char *s1, const char *s2, locale_t l) { return strcoll(s1, s2); }
size_t __strxfrm_l(char *dest, const char *src, size_t n, locale_t l) { return strxfrm(dest, src, n); }
double __strtod_l(const char *nptr, char **endptr, locale_t l) { return strtod(nptr, endptr); }
float __strtof_l(const char *nptr, char **endptr, locale_t l) { return strtof(nptr, endptr); }
size_t __strftime_l(char *s, size_t max, const char *fmt, const struct tm *tm, locale_t l) { return strftime(s, max, fmt, tm); }
int __wcscoll_l(const wchar_t *s1, const wchar_t *s2, locale_t l) { return wcscoll(s1, s2); }
size_t __wcsxfrm_l(wchar_t *dest, const wchar_t *src, size_t n, locale_t l) { return wcsxfrm(dest, src, n); }
size_t __wcsftime_l(wchar_t *wcs, size_t maxsize, const wchar_t *format, const struct tm *timeptr, locale_t l) { return wcsftime(wcs, maxsize, format, timeptr); }
int __iswctype_l(wint_t wc, wctype_t desc, locale_t l) { return iswctype(wc, desc); }
wctype_t __wctype_l(const char *property, locale_t l) { return wctype(property); }
wint_t __towlower_l(wint_t wc, locale_t l) { return towlower(wc); }
wint_t __towupper_l(wint_t wc, locale_t l) { return towupper(wc); }

// --- 6. ABI translation: sysconf and sigaction ---
// The converter renames these imports in the PLUGIN ONLY (sysconf -> glibc_sysconf,
// sigaction -> glibc_sigaction), so Android libraries keep calling the real ones.

long glibc_sysconf(int name) {
    switch (name) { /* case labels are glibc's numbers */
        case 0:   return sysconf(_SC_ARG_MAX);
        case 1:   return sysconf(_SC_CHILD_MAX);
        case 2:   return sysconf(_SC_CLK_TCK);
        case 3:   return sysconf(_SC_NGROUPS_MAX);
        case 4:   return sysconf(_SC_OPEN_MAX);
        case 30:  return sysconf(_SC_PAGESIZE);
        case 43:  return sysconf(_SC_LINE_MAX);
        case 60:  return sysconf(_SC_IOV_MAX);
        case 69:  return sysconf(_SC_GETGR_R_SIZE_MAX);
        case 70:  return sysconf(_SC_GETPW_R_SIZE_MAX);
        case 71:  return sysconf(_SC_LOGIN_NAME_MAX);
        case 75:  return sysconf(_SC_THREAD_STACK_MIN);
        case 83:  return sysconf(_SC_NPROCESSORS_CONF);
        case 84:  return sysconf(_SC_NPROCESSORS_ONLN);
        case 85:  return sysconf(_SC_PHYS_PAGES);
        case 86:  return sysconf(_SC_AVPHYS_PAGES);
        case 149: return sysconf(_SC_MONOTONIC_CLOCK);
        case 180: return sysconf(_SC_HOST_NAME_MAX);
        default:
            fprintf(stderr, "glibc_shim: unmapped sysconf(%d)\n", name);
            errno = EINVAL;
            return -1;
    }
}

/* glibc aarch64 layout of struct sigaction (sigset_t is 128 bytes there) */
struct glibc_sigaction_t {
    void *handler;
    unsigned long mask[16];
    int flags;
    void (*restorer)(void);
};

int glibc_sigaction(int signum, const struct glibc_sigaction_t *act,
                    struct glibc_sigaction_t *oldact) {
    struct sigaction in, out;
    memset(&in, 0, sizeof(in));
    memset(&out, 0, sizeof(out));
    if (act) {
        in.sa_flags = act->flags;
        /* handler and siginfo handler share one slot */
        memcpy(&in.sa_handler, &act->handler, sizeof(void *));
        /* signals 1..64 live in the first word of glibc's set */
        memcpy(&in.sa_mask, &act->mask[0], sizeof(in.sa_mask));
    }
    int r = sigaction(signum, act ? &in : NULL, oldact ? &out : NULL);
    if (r == 0 && oldact) {
        memset(oldact, 0, sizeof(*oldact));
        oldact->flags = out.sa_flags;
        memcpy(&oldact->handler, &out.sa_handler, sizeof(void *));
        memcpy(&oldact->mask[0], &out.sa_mask, sizeof(out.sa_mask));
    }
    return r;
}
