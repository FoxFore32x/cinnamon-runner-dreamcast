/* KallistiOS dlfcn compatibility layer
 *
 * POSIX-style dlopen/dlsym/dlclose/dlerror on top of KOS's klibrary
 * (kos/library.h) and kernel export table (kos/exports.h).
 */
#ifndef __KOS_DLFCN_H
#define __KOS_DLFCN_H

#include <sys/cdefs.h>

__BEGIN_DECLS

/* dlopen() flags. KOS resolves everything at load time, so LAZY/NOW are
   accepted but behave identically; GLOBAL/LOCAL are accepted and ignored. */
#define RTLD_LAZY    0x0001
#define RTLD_NOW     0x0002
#define RTLD_GLOBAL  0x0100
#define RTLD_LOCAL   0x0000

/* dlsym() pseudo-handles */
#define RTLD_DEFAULT ((void *)0)   /* search kernel/global export table */
#define RTLD_NEXT    ((void *)-1)  /* not supported; dlsym returns NULL */

void *dlopen(const char *filename, int flags);
void *dlsym(void *handle, const char *symbol);
int   dlclose(void *handle);
char *dlerror(void);

__END_DECLS

#endif /* __KOS_DLFCN_H */
