/*
 * Fix for a factory jmcs crash (Clarity 1.F1A2.45) that ended CarPlay while it was connecting:
 * SIGSEGV in iap2_storage_detach+27, fault address 0x20d1, six times 2026-12-19 to 12-24.
 *
 * The iPhone describes its music library over iAP2. jmcs keeps one local library per phone. When
 * a second one is reported (iap2_scan_libraries_info), jmcs sets it up over the first, is refused
 * by mc_ios_dev_child_register ("default" child already there), and on that error calls
 * iap2_storage_detach(sc->handle). The function takes sc, not the handle, so it dereferences a
 * small number (handle 0x2009 + 0xc8 = 0x20d1).
 *
 * Two patches, both in iap2_scan_libraries_info:
 *   1. A second local library is skipped while the first is attached; the first keeps working.
 *   2. The wrong iap2_storage_detach(handle) call is removed. The caller's own error path right
 *      after it already calls iap2_storage_detach(sc), so any other failure is cleaned up once,
 *      correctly.
 * tests/test_iap2_fix.py runs jmcs's own code with and without these patches.
 */
#include "iap2_fix.h"

#include <string.h>
#include <sys/mman.h>

#define OFF_LIB_TYPE_CHECK 0x000ea6b4u /* loop body: r4 = library, r5 = sc */
#define OFF_LIB_NEXT       0x000ea6a4u /* loop head: fetch the next library */
#define OFF_LIB_NOT_LOCAL  0x000ea758u /* library type other than 0 (local) */
#define OFF_LIB_LOCAL      0x000ea6beu /* local library, after the replaced instructions */
#define OFF_BAD_DETACH     0x000ea724u /* loads the handle, then calls iap2_storage_detach with it */
#define BAD_DETACH_CALL    4u          /* the call itself, from OFF_BAD_DETACH */
#define PATCH_PAGE_SIZE 4096u
#define THUMB 1u

/* ldrb r3,[r4,#8]; cmp r3,#0; bne NOT_LOCAL; ldr.w r7,[r6,#0x538] */
static const uint8_t kExpectTypeCheck[10] = {0x23,0x7a,0x00,0x2b,0x4e,0xd1,0xd6,0xf8,0x38,0x75};
/* ldr r0,[r5,#0x74]; cbz r0,+2; bl iap2_storage_detach */
static const uint8_t kExpectBadDetach[8] = {0x68,0x6f,0x08,0xb1,0xff,0xf7,0x0e,0xfb};
static const uint8_t kNopW[4] = {0xaf,0xf3,0x00,0x80};
static const uint8_t kLdrPcLiteral[4] = {0xdf,0xf8,0x00,0xf0}; /* ldr.w pc,[pc,#0] */

/* Addresses the detour continues at; the order is used by the assembly below. */
__attribute__((used)) static uintptr_t g_resume[3]; /* next library, not local, local */
static cl_log_fn g_log;

__attribute__((used)) static void log_skipped_library(void) {
    if (g_log) g_log("[cp_p2] iap2: second music library from the phone skipped (factory crash avoided)\n");
}

/*
 * Entered from OFF_LIB_TYPE_CHECK. r12 is free there (it follows a call), sp is 8-byte aligned,
 * and at "next library" only r4-r11 and the stack are read. "Not local" reads r3.
 * sc + 0x74 is the attached library's handle; 0 when none is.
 */
__attribute__((naked, used)) static void library_detour(void) {
    __asm__ volatile(
        ".syntax unified\n"
        "ldrb   r3, [r4, #8]\n"
        "cmp    r3, #0\n"
        "bne    2f\n"
        "ldr    r12, [r5, #0x74]\n"
        "cmp.w  r12, #0\n"
        "bne    1f\n"
        "ldr.w  r7, [r6, #0x538]\n"
        "ldr.w  r12, 4f\n"
        "5: add r12, pc\n"
        "ldr.w  pc, [r12, #8]\n"
        "1: bl  log_skipped_library\n"
        "ldr.w  r12, 7f\n"
        "6: add r12, pc\n"
        "ldr.w  pc, [r12, #0]\n"
        "2: ldr.w r12, 9f\n"
        "8: add r12, pc\n"
        "ldr.w  pc, [r12, #4]\n"
        ".balign 4\n"
        "4: .word g_resume - (5b + 4)\n"
        "7: .word g_resume - (6b + 4)\n"
        "9: .word g_resume - (8b + 4)\n");
}

int cl_iap2_fix_install(uintptr_t jmcs_base, cl_log_fn log) {
    uint8_t *type_check = (uint8_t *)(jmcs_base + OFF_LIB_TYPE_CHECK);
    uint8_t *bad_detach = (uint8_t *)(jmcs_base + OFF_BAD_DETACH);
    if (memcmp(type_check, kExpectTypeCheck, sizeof(kExpectTypeCheck)) != 0 ||
        memcmp(bad_detach, kExpectBadDetach, sizeof(kExpectBadDetach)) != 0) {
        log("[cp_p2] iap2: library code differs from 1.F1A2.45, crash fix not applied\n");
        return 0;
    }
    /* Both patches are in the same page. */
    void *page = (void *)((uintptr_t)type_check & ~(uintptr_t)(PATCH_PAGE_SIZE - 1));
    if (mprotect(page, PATCH_PAGE_SIZE, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        log("[cp_p2] iap2: mprotect failed, crash fix not applied\n");
        return 0;
    }
    g_log = log;
    g_resume[0] = (jmcs_base + OFF_LIB_NEXT) | THUMB;
    g_resume[1] = (jmcs_base + OFF_LIB_NOT_LOCAL) | THUMB;
    g_resume[2] = (jmcs_base + OFF_LIB_LOCAL) | THUMB;

    uint32_t detour = (uint32_t)(uintptr_t)library_detour | THUMB;
    memcpy(type_check, kLdrPcLiteral, sizeof(kLdrPcLiteral));
    memcpy(type_check + sizeof(kLdrPcLiteral), &detour, sizeof(detour));
    memcpy(bad_detach + BAD_DETACH_CALL, kNopW, sizeof(kNopW));
    __builtin___clear_cache((char *)type_check, (char *)bad_detach + sizeof(kExpectBadDetach));
    if (mprotect(page, PATCH_PAGE_SIZE, PROT_READ | PROT_EXEC) != 0)
        log("[cp_p2] iap2: page left writable after the patch\n");
    log("[cp_p2] iap2: music library crash fix applied\n");
    return 1;
}
