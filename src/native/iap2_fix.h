#ifndef CLARITYLINK_IAP2_FIX_H
#define CLARITYLINK_IAP2_FIX_H

#include <stdint.h>

typedef void (*cl_log_fn)(const char *msg);

/*
 * Patches the factory jmcs crash in its iAP2 music-library code. Call once, before jmcs has
 * started any thread. Returns 1 when patched, 0 when the bytes differ from firmware 1.F1A2.45
 * or memory could not be made writable (jmcs is then left untouched).
 */
int cl_iap2_fix_install(uintptr_t jmcs_base, cl_log_fn log);

#endif
