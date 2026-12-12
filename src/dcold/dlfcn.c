/* KallistiOS dlfcn compatibility layer */

#include "dlfcn.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include <kos/library.h>
#include <kos/exports.h>

#define DL_ERR_LEN 128

static char dl_err_buf[DL_ERR_LEN];
static int  dl_err_set = 0;

static void dl_set_error(const char *fmt, const char *arg) {
    snprintf(dl_err_buf, sizeof(dl_err_buf), fmt, arg ? arg : "(null)");
    dl_err_set = 1;
}

/* Derive a library name from a path: "/rd/foo.klf" -> "foo" */
static void dl_make_name(const char *path, char *out, size_t len) {
    const char *base = strrchr(path, '/');
    const char *dot;
    size_t n;

    base = base ? base + 1 : path;
    dot = strrchr(base, '.');
    n = dot && dot != base ? (size_t)(dot - base) : strlen(base);

    if(n >= len)
        n = len - 1;

    memcpy(out, base, n);
    out[n] = '\0';
}

void *dlopen(const char *filename, int flags) {
    klibrary_t *lib;
    char name[64];

    (void)flags;

    /* dlopen(NULL) = handle for the main program; map to RTLD_DEFAULT. */
    if(!filename)
        return RTLD_DEFAULT;

    dl_make_name(filename, name, sizeof(name));

    lib = library_open(name, filename);
    if(!lib) {
        dl_set_error("dlopen: unable to load '%s'", filename);
        return NULL;
    }

    return lib;
}

void *dlsym(void *handle, const char *symbol) {
    void *ptr = NULL;

    if(!symbol) {
        dl_set_error("dlsym: null symbol name%s", "");
        return NULL;
    }

    if(handle == RTLD_NEXT) {
        dl_set_error("dlsym: RTLD_NEXT not supported (%s)", symbol);
        return NULL;
    }

    /* KOS has no per-library symbol lookup; search the global export table. */
    {
        export_sym_t *sym = export_lookup(symbol);
        if(sym)
            ptr = (void *)sym->ptr;
    }

    if(!ptr)
        dl_set_error("dlsym: symbol '%s' not found", symbol);

    return ptr;
}

int dlclose(void *handle) {
    if(handle == RTLD_DEFAULT)
        return 0;

    if(!handle || handle == RTLD_NEXT) {
        dl_set_error("dlclose: invalid handle%s", "");
        return -1;
    }

    if(library_close((klibrary_t *)handle) < 0) {
        dl_set_error("dlclose: failed to close library%s", "");
        return -1;
    }

    return 0;
}

char *dlerror(void) {
    /* POSIX: returns the last error once, then NULL until the next error. */
    if(!dl_err_set)
        return NULL;

    dl_err_set = 0;
    return dl_err_buf;
}
