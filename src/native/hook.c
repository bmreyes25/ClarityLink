/*
 * ClarityLink native hook: LD_PRELOAD interposer for the stock jmcs
 * CarPlay receiver on the 2018 Honda Clarity (MY16ADA, firmware 1.F1A2.45)
 * and the Thai 2017 CR-V (MY16ADA, firmware 1.F195.90).
 *
 * Adapted from carl0sra1n/CivicAltScreen native/hook.c (Civic 1.F186.69).
 * Clarity changes:
 *   - jmcs symbol offsets for jmcs SHA-256
 *     cbc7ba881648fb8ffdfcc4c1100a028345c37134a2ae3b9dff7d76572851c232.
 *   - Firmware guard: the prologue bytes at all three offsets are compared
 *     with the archived Clarity binary before anything is patched. On a
 *     mismatch the hook stays passive and jmcs runs as a stock one-screen
 *     receiver (no /info, SETUP or suggestUI overrides).
 *   - jmcs base lookup scans all of /proc/self/maps and requires the
 *     file-offset-0 executable mapping of jmcs or jmcs.real.
 *   - Privacy: no RTSP/plist content is logged and no SETUP plists are
 *     dumped; /info is captured once, only until cp_info_override.bin exists.
 *     Upstream's decrypted-video TCP viewers (50112/50113) and .h264 dump are
 *     removed.
 *   - Network: the Type111 data listener (50111) accepts only the peer
 *     address of the CarPlay control connection that negotiated stream 111;
 *     any other host is closed immediately.
 *   - Derived stream key/IV are wiped after use; the captured master key is
 *     wiped when the control connection closes.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <unistd.h>

#include "iap2_fix.h"

static int (*real_accept)(int, struct sockaddr *, socklen_t *) = NULL;
static ssize_t (*real_recv)(int, void *, size_t, int) = NULL;
static ssize_t (*real_send)(int, const void *, size_t, int) = NULL;
static ssize_t (*real_read)(int, void *, size_t) = NULL;
static ssize_t (*real_write)(int, const void *, size_t) = NULL;
static ssize_t (*real_writev)(int, const struct iovec *, int) = NULL;
static int (*real_close)(int) = NULL;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static uint8_t g_tracked_fd[1024];
static uint8_t g_expect_info_resp[1024];
static uint8_t g_expect_setup1_resp[1024];
static uint8_t g_expect_setup111_resp[1024];
static uint8_t g_expect_suggestui_resp[1024];
static int g_suggestui_cseq[1024];
static uint8_t g_allow_dual[1024];
static int g_stream111_started = 0;

/*
 * Key derivation & AES-CTR state for stream 111 using jmcs internal functions.
 * Symtab values per firmware (Thumb bit set on the AES entries); the derive
 * offset is kept even (it is patched as data and called |1). The firmware guard
 * picks the first entry whose three prologues match.
 *   Clarity 1.F1A2.45 (jmcs cbc7ba88...): derive 0x00288d19, init 0x0028d9b5, update 0x0028d9dd
 *   CR-V    1.F195.90 (jmcs 0eb6600b...): derive 0x002903d1, init 0x0029506d, update 0x00295095
 */
struct jmcs_offsets { const char *name; uintptr_t derive, aes_init, aes_upd; };
static const struct jmcs_offsets kFirmwares[] = {
    {"Clarity 1.F1A2.45", 0x00288d18u, 0x0028d9b5u, 0x0028d9ddu},
    {"CR-V 1.F195.90",    0x002903d0u, 0x0029506du, 0x00295095u},
};
static const struct jmcs_offsets *g_fw = NULL;
#define OFF_DERIVE_SCREEN (g_fw->derive)
#define OFF_AES_CTR_INIT  (g_fw->aes_init)
#define OFF_AES_CTR_UPD   (g_fw->aes_upd)

#define LOG_PATH "/data/local/tmp/cp_p2.log"
#define LOG_MAX_BYTES (4 * 1024 * 1024)
/* Only the factory display process may read the decrypted stream socket. */
#define CLUSTER_APP_DATA_DIR "/data/data/com.mitsubishielectric.ada.app.externaldisplay"
#define INFO_ORIG_PATH "/data/local/tmp/cp_info_orig.bin"
#define INFO_OVERRIDE_PATH "/data/local/tmp/cp_info_override.bin"
/* Test switch (issue #234): when this file exists, stock's 422 reply to suggestUI is passed through. */
#define SUGGESTUI_STOCK_PATH "/data/local/tmp/cp_suggestui_stock"
#define LOG_LINE_MAX 512

/* First 8 bytes of each function; identical in every supported jmcs. */
static const uint8_t kExpectDerive[8] = {0x2d,0xe9,0xf0,0x4d,0x92,0x46,0x20,0x4f};
static const uint8_t kExpectAesInit[8] = {0x38,0xb5,0x04,0x46,0x15,0x46,0x08,0x46};
static const uint8_t kExpectAesUpd[8] = {0x2d,0xe9,0xf7,0x4f,0x04,0x46,0x15,0x46};

typedef int (*fn_derive_screen_t)(const void *master, size_t master_len,
                                  uint64_t stream_id, uint8_t *out_key, uint8_t *out_iv);
typedef int (*fn_aes_init_t)(void *ctx, const uint8_t *key, const uint8_t *iv);
typedef int (*fn_aes_upd_t)(void *ctx, const uint8_t *in, size_t len, uint8_t *out);

static uintptr_t g_jmcs_base = 0;
static uint8_t g_orig_derive_bytes[8];
static int g_orig_saved = 0;
static int g_derive_hooked = 0;
static volatile uint64_t g_s111_stream_id = 0;
static volatile int g_s111_id_ready = 0;
static uint8_t g_master_key[32];
static size_t g_master_len = 0;
static volatile int g_master_ready = 0;
/* -1 = not checked yet, 0 = mismatch (stay passive), 1 = Clarity jmcs verified */
static int g_fw_state = -1;

static pthread_mutex_t g_viewer_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_mc_fd = -1;
static int g_viewer_started = 0;
/* Peer of the control connection that negotiated stream 111 (v4 as v4-mapped). */
static struct in6_addr g_ctrl_peer;
static volatile int g_ctrl_peer_ok = 0;
static uint8_t g_sps_pps[512];
static size_t g_sps_pps_len = 0;
/*
 * Socket buffering between the iPhone and the cluster decoder: about 1-2 s of map video
 * each way, so short cluster-side stalls (IDR flushes, GC) do not throttle the iPhone's
 * encoder. Kept at 256 KiB because the unit runs with ~35 MB of free low memory and the
 * kernel can double these sizes (issue #234).
 * If the cluster app stops reading for longer than MC_SEND_TIMEOUT_MS, the viewer is
 * dropped instead of stalling the stream thread; on reconnect it is resynced from
 * SPS/PPS plus the GOP since the last IDR. The iPhone sends IDRs rarely on this stream, so
 * once the GOP outgrows GOP_BUF_SIZE a reconnect decodes from a missing reference and the
 * map stays garbled until CarPlay restarts. The timeout is 2 s so that cluster-side pauses
 * (seen at boot and during activity changes) no longer drop the viewer; this thread is
 * the hook's own stream-111 reader, so a pause holds back only the cluster map, buffered
 * by S111_RCVBUF_BYTES, never the main screen.
 */
#define S111_RCVBUF_BYTES (256 * 1024)
#define MC_SNDBUF_BYTES (256 * 1024)
#define KEY_WAIT_POLL_US 20000
#define MC_SEND_TIMEOUT_MS 2000
#define GOP_BUF_SIZE (512 * 1024)
static uint8_t g_gop_buf[GOP_BUF_SIZE];
static size_t g_gop_len = 0;
static uint32_t g_gop_offsets[512];
static uint32_t g_gop_sizes[512];
static int g_gop_count = 0;

static const uint8_t kEmptyDictBplist[42] = {
    0x62,0x70,0x6c,0x69,0x73,0x74,0x30,0x30,0xd0,0x08,0x00,0x00,0x00,0x00,0x00,0x00,
    0x01,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x09
};

static int is_jmcs_text_mapping(const char *line) {
    /* "start-end perms offset dev inode path" */
    if (!strstr(line, " r-xp 00000000 ")) return 0;
    const char *slash = strrchr(line, '/');
    if (!slash) return 0;
    return strcmp(slash, "/jmcs") == 0 || strcmp(slash, "/jmcs.real") == 0;
}

static uintptr_t find_jmcs_base(void) {
    if (g_jmcs_base) return g_jmcs_base;
    int fd = open("/proc/self/maps", O_RDONLY);
    if (fd < 0) return 0;
    char buf[4096];
    char line[512];
    size_t llen = 0;
    ssize_t n;
    while (!g_jmcs_base && (n = real_read(fd, buf, sizeof(buf))) > 0) {
        for (ssize_t i = 0; i < n; i++) {
            char c = buf[i];
            if (c != '\n') {
                if (llen + 1 < sizeof(line)) line[llen++] = c;
                continue;
            }
            line[llen] = '\0';
            llen = 0;
            if (is_jmcs_text_mapping(line)) {
                g_jmcs_base = (uintptr_t)strtoul(line, NULL, 16);
                break;
            }
        }
    }
    real_close(fd);
    return g_jmcs_base;
}

static const uint8_t kSetup1Template[124] = {
    0x62,0x70,0x6c,0x69,0x73,0x74,0x30,0x30,0xd3,0x01,0x02,0x03,0x04,0x07,0x08,0x5f,
    0x10,0x0f,0x65,0x6e,0x61,0x62,0x6c,0x65,0x64,0x46,0x65,0x61,0x74,0x75,0x72,0x65,
    0x73,0x59,0x65,0x76,0x65,0x6e,0x74,0x50,0x6f,0x72,0x74,0x5a,0x74,0x69,0x6d,0x69,
    0x6e,0x67,0x50,0x6f,0x72,0x74,0xa2,0x05,0x06,0x59,0x61,0x6c,0x74,0x53,0x63,0x72,
    0x65,0x65,0x6e,0x59,0x76,0x69,0x65,0x77,0x41,0x72,0x65,0x61,0x73,0x11,0xc3,0x51,
    0x11,0xc3,0x52,0x08,0x0f,0x21,0x2b,0x36,0x39,0x43,0x4d,0x50,0x00,0x00,0x00,0x00,
    0x00,0x00,0x01,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x09,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x53
};

static const uint8_t kSetup111Template[85] = {
    0x62,0x70,0x6c,0x69,0x73,0x74,0x30,0x30,0xd1,0x01,0x02,0x57,0x73,0x74,0x72,0x65,
    0x61,0x6d,0x73,0xa1,0x03,0xd2,0x04,0x05,0x06,0x07,0x58,0x64,0x61,0x74,0x61,0x50,
    0x6f,0x72,0x74,0x54,0x74,0x79,0x70,0x65,0x11,0xc3,0xbf,0x10,0x6f,0x08,0x0b,0x13,
    0x15,0x1a,0x23,0x28,0x2b,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x01,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x08,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x2d
};

static void resolve_syms(void) {
    if (!real_accept) real_accept = dlsym(RTLD_NEXT, "accept");
    if (!real_recv) real_recv = dlsym(RTLD_NEXT, "recv");
    if (!real_send) real_send = dlsym(RTLD_NEXT, "send");
    if (!real_read) real_read = dlsym(RTLD_NEXT, "read");
    if (!real_write) real_write = dlsym(RTLD_NEXT, "write");
    if (!real_writev) real_writev = dlsym(RTLD_NEXT, "writev");
    if (!real_close) real_close = dlsym(RTLD_NEXT, "close");
}

/* Each line is prefixed with wall-clock milliseconds, the same format as the module's
 * cluster111.log, so hook, module and logcat events can be lined up (issue #234). */
static void log_raw(const char *buf, size_t len) {
    char line[LOG_LINE_MAX];
    struct timeval tv;
    gettimeofday(&tv, NULL);
    int n = snprintf(line, sizeof(line), "%lld ",
                     (long long)tv.tv_sec * 1000LL + (long long)(tv.tv_usec / 1000));
    if (n < 0) return;
    size_t room = sizeof(line) - (size_t)n;
    size_t copy = len < room ? len : room;
    memcpy(line + n, buf, copy);
    int flags = O_WRONLY | O_CREAT | O_APPEND;
    struct stat st;
    if (stat(LOG_PATH, &st) == 0 && st.st_size > LOG_MAX_BYTES) flags |= O_TRUNC;
    int fd = open(LOG_PATH, flags, 0600);
    if (fd >= 0) {
        real_write(fd, line, (size_t)n + copy);
        real_close(fd);
    }
}

static void log_str(const char *s) {
    log_raw(s, strlen(s));
}

static void dump_file(const char *path, const uint8_t *data, size_t len) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd >= 0) {
        real_write(fd, data, len);
        real_close(fd);
    }
}

static int read_override_file(const char *path, uint8_t *dst, size_t max_len) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    ssize_t r = real_read(fd, dst, max_len);
    real_close(fd);
    return (r > 0) ? (int)r : -1;
}

/*
 * Minimal, bounds-checked binary-plist reader: reads integer values from the
 * top-level dictionary by key. Used to take eventPort/timingPort from jmcs's
 * session SETUP reply by name. Per the Clarity jmcs (Ghidra:
 * AirPlayReceiverSessionSetup) that reply holds exactly {timingPort,
 * eventPort}; their serialized order depends on CFLite hashing, so position
 * must not be assumed.
 */
#define BP_TRAILER 32

static int bp_be(const uint8_t *bp, size_t len, size_t off, size_t n, uint64_t *out) {
    if (n == 0 || n > 8 || off > len || len - off < n) return -1;
    uint64_t v = 0;
    for (size_t k = 0; k < n; k++) v = (v << 8) | bp[off + k];
    *out = v;
    return 0;
}

static int bp_obj_off(const uint8_t *bp, size_t len, uint64_t ref, size_t *off) {
    size_t ofs_size = bp[len - 26];
    uint64_t nobj, table, o;
    if (bp_be(bp, len, len - 24, 8, &nobj) || bp_be(bp, len, len - 8, 8, &table)) return -1;
    if (ref >= nobj || table >= len || ofs_size == 0 || ofs_size > 8) return -1;
    if (bp_be(bp, len, (size_t)table + (size_t)ref * ofs_size, ofs_size, &o) || o >= len - BP_TRAILER) return -1;
    *off = (size_t)o;
    return 0;
}

/* Count prefix for an object whose low nibble may be 0xF (count follows as an int object). */
static int bp_count(const uint8_t *bp, size_t len, size_t off, size_t *count, size_t *data_off) {
    size_t c = bp[off] & 0x0f;
    size_t d = off + 1;
    if (c == 0x0f) {
        uint64_t v;
        if (d >= len || (bp[d] & 0xf0) != 0x10) return -1;
        size_t n = (size_t)1 << (bp[d] & 0x0f);
        if (bp_be(bp, len, d + 1, n, &v) || v > len) return -1;
        c = (size_t)v;
        d += 1 + n;
    }
    *count = c;
    *data_off = d;
    return 0;
}

/* Finds the value object offset for key in the dict at dict_off; *nkeys = dict size. */
static int bp_dict_value(const uint8_t *bp, size_t len, size_t dict_off, const char *key,
                         size_t *voff, size_t *nkeys) {
    size_t ref_size = bp[len - 25];
    size_t count, data, klen = strlen(key);
    if (ref_size == 0 || ref_size > 8 || (bp[dict_off] & 0xf0) != 0xd0) return -1;
    if (bp_count(bp, len, dict_off, &count, &data)) return -1;
    *nkeys = count;
    for (size_t i = 0; i < count; i++) {
        uint64_t kref, vref;
        size_t koff, slen, sdata;
        if (bp_be(bp, len, data + i * ref_size, ref_size, &kref) ||
            bp_be(bp, len, data + (count + i) * ref_size, ref_size, &vref)) return -1;
        if (bp_obj_off(bp, len, kref, &koff) || (bp[koff] & 0xf0) != 0x50) continue;
        if (bp_count(bp, len, koff, &slen, &sdata) || slen != klen || sdata + slen > len) continue;
        if (memcmp(bp + sdata, key, klen) != 0) continue;
        return bp_obj_off(bp, len, vref, voff);
    }
    return -1;
}

static int bp_top_off(const uint8_t *bp, size_t len, size_t *off) {
    uint64_t top;
    if (len < 8 + BP_TRAILER || memcmp(bp, "bplist00", 8) != 0) return -1;
    if (bp_be(bp, len, len - 16, 8, &top)) return -1;
    return bp_obj_off(bp, len, top, off);
}

static int bp_int_at(const uint8_t *bp, size_t len, size_t voff, uint64_t *out) {
    if ((bp[voff] & 0xf0) != 0x10) return -1;
    size_t n = (size_t)1 << (bp[voff] & 0x0f);
    if (n == 16) {  /* 128-bit form CF uses for uint64 >= 2^63: low 8 bytes carry the value */
        uint64_t hi;
        if (bp_be(bp, len, voff + 1, 8, &hi) || hi != 0) return -1;
        return bp_be(bp, len, voff + 9, 8, out);
    }
    return bp_be(bp, len, voff + 1, n, out);
}

/* Returns 0 and sets *out if the top-level dict has an integer under key; *nkeys = dict size. */
static int bplist_dict_get_uint(const uint8_t *bp, size_t len, const char *key,
                                uint64_t *out, size_t *nkeys) {
    size_t top, voff;
    if (bp_top_off(bp, len, &top) || bp_dict_value(bp, len, top, key, &voff, nkeys)) return -1;
    return bp_int_at(bp, len, voff, out);
}

/* SETUP request {streams: [{..., streamConnectionID: int64}]} -> first stream's ID. */
static int bplist_stream_connection_id(const uint8_t *bp, size_t len, uint64_t *out) {
    size_t top, arr, n, data, elem, voff, nkeys;
    uint64_t ref;
    if (bp_top_off(bp, len, &top) || bp_dict_value(bp, len, top, "streams", &arr, &nkeys)) return -1;
    if ((bp[arr] & 0xf0) != 0xa0 || bp_count(bp, len, arr, &n, &data) || n < 1) return -1;
    if (bp_be(bp, len, data, bp[len - 25], &ref) || bp_obj_off(bp, len, ref, &elem)) return -1;
    if (bp_dict_value(bp, len, elem, "streamConnectionID", &voff, &nkeys)) return -1;
    return bp_int_at(bp, len, voff, out);
}

static int mem_find(const uint8_t *hay, size_t hlen, const char *needle) {
    size_t nlen = strlen(needle);
    if (hlen < nlen) return 0;
    for (size_t i = 0; i + nlen <= hlen; i++) {
        if (memcmp(hay + i, needle, nlen) == 0) return 1;
    }
    return 0;
}

static int firmware_verified(void) {
    if (g_fw_state >= 0) return g_fw_state;
    uintptr_t base = find_jmcs_base();
    if (!base) {
        log_str("[cp_p2] firmware guard: jmcs mapping not found, staying passive\n");
        g_fw_state = 0;
        return 0;
    }
    for (size_t i = 0; i < sizeof(kFirmwares) / sizeof(kFirmwares[0]); i++) {
        const struct jmcs_offsets *fw = &kFirmwares[i];
        const uint8_t *derive = (const uint8_t *)(base + fw->derive);
        const uint8_t *ainit = (const uint8_t *)(base + (fw->aes_init & ~1u));
        const uint8_t *aupd = (const uint8_t *)(base + (fw->aes_upd & ~1u));
        if (memcmp(derive, kExpectDerive, 8) == 0 &&
            memcmp(ainit, kExpectAesInit, 8) == 0 &&
            memcmp(aupd, kExpectAesUpd, 8) == 0) {
            g_fw = fw;
            break;
        }
    }
    g_fw_state = g_fw ? 1 : 0;
    if (g_fw) {
        char msg[96];
        snprintf(msg, sizeof(msg), "[cp_p2] firmware guard: %s jmcs verified\n", g_fw->name);
        log_str(msg);
    } else log_str("[cp_p2] firmware guard: jmcs bytes match no supported firmware, staying passive\n");
    return g_fw_state;
}

static int my_derive_hook(const void *master, size_t master_len,
                          uint64_t stream_id, uint8_t *out_key, uint8_t *out_iv) {
    /* Restore original 8 bytes so we can call original directly */
    uintptr_t addr = g_jmcs_base + OFF_DERIVE_SCREEN;
    uint8_t *target = (uint8_t *)addr;
    memcpy(target, g_orig_derive_bytes, 8);
    __builtin___clear_cache((char *)target, (char *)(target + 8));

    if (master && master_len > 0 && master_len <= sizeof(g_master_key)) {
        memcpy(g_master_key, master, master_len);
        g_master_len = master_len;
        g_master_ready = 1;
        log_str("[cp_p2] captured AirPlay master key!\n");
    }

    fn_derive_screen_t orig = (fn_derive_screen_t)(uintptr_t)(addr | 1u);
    return orig(master, master_len, stream_id, out_key, out_iv);
}

static int install_derive_hook(void) {
    if (g_derive_hooked) return 1;
    if (!firmware_verified()) return 0;
    uintptr_t base = find_jmcs_base();
    uintptr_t addr = base + OFF_DERIVE_SCREEN;
    uintptr_t page = addr & ~0xfffu;
    if (mprotect((void *)page, 4096, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        log_str("[cp_p2] mprotect failed\n");
        return 0;
    }
    g_derive_hooked = 1;
    uint8_t *target = (uint8_t *)addr;
    if (!g_orig_saved) {
        memcpy(g_orig_derive_bytes, target, 8);
        g_orig_saved = 1;
    }
    /* Thumb-2: ldr.w pc, [pc, #0] -> 0xf8df 0xf000 (little-endian: df f8 00 f0) */
    target[0] = 0xdf;
    target[1] = 0xf8;
    target[2] = 0x00;
    target[3] = 0xf0;
    uint32_t fn_addr = (uint32_t)(uintptr_t)my_derive_hook;
    memcpy(target + 4, &fn_addr, 4);
    __builtin___clear_cache((char *)target, (char *)(target + 8));
    char msg[96];
    int n = snprintf(msg, sizeof(msg), "[cp_p2] hooked derive at 0x%x (base=0x%x)\n",
                     (unsigned)addr, (unsigned)base);
    if (n > 0) log_raw(msg, (size_t)n);
    return 1;
}

static void wipe(void *p, size_t n) {
    volatile uint8_t *v = (volatile uint8_t *)p;
    while (n--) *v++ = 0;
}

/* Peer address of a connected socket as IPv6 (IPv4 peers become ::ffff:a.b.c.d). */
static int peer_in6(int fd, struct in6_addr *out) {
    struct sockaddr_storage ss;
    socklen_t sl = sizeof(ss);
    if (getpeername(fd, (struct sockaddr *)&ss, &sl) != 0) return -1;
    if (ss.ss_family == AF_INET6) {
        *out = ((struct sockaddr_in6 *)&ss)->sin6_addr;
        return 0;
    }
    if (ss.ss_family == AF_INET) {
        memset(out, 0, sizeof(*out));
        out->s6_addr[10] = 0xff;
        out->s6_addr[11] = 0xff;
        memcpy(&out->s6_addr[12], &((struct sockaddr_in *)&ss)->sin_addr, 4);
        return 0;
    }
    return -1;
}

static int read_exact(int fd, uint8_t *buf, size_t n) {
    size_t got = 0;
    while (got < n) {
        ssize_t r = real_read(fd, buf + got, n - got);
        if (r <= 0) return -1;
        got += (size_t)r;
    }
    return 0;
}

static int send_all(int fd, const uint8_t *data, size_t len) {
    size_t off = 0;
    while (off < len) {
        ssize_t w = real_send(fd, data + off, len - off, MSG_NOSIGNAL);
        if (w <= 0) return -1;
        off += (size_t)w;
    }
    return 0;
}

static void mc_send_packet(uint8_t flags, const uint8_t *data, size_t len) {
    if (len == 0) return;
    uint8_t hdr[5];
    uint32_t l = (uint32_t)len;
    hdr[0] = (uint8_t)(l >> 24);
    hdr[1] = (uint8_t)(l >> 16);
    hdr[2] = (uint8_t)(l >> 8);
    hdr[3] = (uint8_t)l;
    hdr[4] = flags;
    int dropped = 0;
    pthread_mutex_lock(&g_viewer_lock);
    if (g_mc_fd >= 0) {
        if (send_all(g_mc_fd, hdr, 5) < 0 || send_all(g_mc_fd, data, len) < 0) {
            real_close(g_mc_fd);
            g_mc_fd = -1;
            dropped = 1;
        }
    }
    pthread_mutex_unlock(&g_viewer_lock);
    if (dropped) log_str("[cp_p2] mc_unix viewer slow or gone; dropped, will resync on reconnect\n");
}

static void gop_append_nalu(const uint8_t *nalu_with_sc, size_t len, int is_idr) {
    pthread_mutex_lock(&g_viewer_lock);
    if (is_idr) {
        g_gop_len = 0;
        g_gop_count = 0;
    } else if (g_gop_count == 0) {
        pthread_mutex_unlock(&g_viewer_lock);
        return;
    }
    static int overflow_logged = 0;
    int log_overflow = 0;
    if (is_idr) overflow_logged = 0;
    if (g_gop_count < 512 && g_gop_len + len <= GOP_BUF_SIZE) {
        g_gop_offsets[g_gop_count] = (uint32_t)g_gop_len;
        g_gop_sizes[g_gop_count] = (uint32_t)len;
        memcpy(g_gop_buf + g_gop_len, nalu_with_sc, len);
        g_gop_len += len;
        g_gop_count++;
    } else if (!overflow_logged) {
        overflow_logged = 1;
        log_overflow = 1;
    }
    pthread_mutex_unlock(&g_viewer_lock);
    /* Past this point a reconnecting viewer cannot rebuild the picture until the next IDR (issue #234). */
    if (log_overflow) log_str("[cp_p2] GOP catch-up buffer full; a reconnect before the next IDR shows artifacts\n");
}

/* Packet flags on @cp_s111: 0 live media, 1 codec config, 2 catch-up replay (decode, don't draw). */
#define MC_FLAG_REPLAY 2

static void mc_send_gop_locked(int fd) {
    for (int i = 0; i < g_gop_count; i++) {
        uint32_t off = g_gop_offsets[i];
        uint32_t sz = g_gop_sizes[i];
        uint8_t hdr[5] = {
            (uint8_t)(sz >> 24), (uint8_t)(sz >> 16),
            (uint8_t)(sz >> 8), (uint8_t)sz, MC_FLAG_REPLAY
        };
        if (send_all(fd, hdr, 5) < 0 || send_all(fd, g_gop_buf + off, sz) < 0) break;
    }
}

static int unix_peer_allowed(int c) {
    struct ucred cred;
    socklen_t cl = sizeof(cred);
    if (getsockopt(c, SOL_SOCKET, SO_PEERCRED, &cred, &cl) != 0) return 0;
    if (cred.uid == 0) return 1;
    struct stat st;
    if (stat(CLUSTER_APP_DATA_DIR, &st) != 0) return 0;
    return cred.uid == st.st_uid;
}

static void set_viewer_socket_options(int c) {
    int sndbuf = MC_SNDBUF_BYTES;
    struct timeval tv = {MC_SEND_TIMEOUT_MS / 1000, (MC_SEND_TIMEOUT_MS % 1000) * 1000};
    if (setsockopt(c, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf)) != 0)
        log_str("[cp_p2] mc_unix SO_SNDBUF not applied; using kernel default\n");
    if (setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) != 0)
        log_str("[cp_p2] mc_unix SO_SNDTIMEO not applied; viewer sends may block\n");
}

static void *mc_unix_thread(void *arg) {
    (void)arg;
    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    if (s < 0) return NULL;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    const char *name = "cp_s111";
    size_t nlen = strlen(name);
    addr.sun_path[0] = '\0';
    memcpy(addr.sun_path + 1, name, nlen);
    socklen_t alen = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + nlen);

    if (bind(s, (struct sockaddr *)&addr, alen) < 0 || listen(s, 2) < 0) {
        real_close(s);
        return NULL;
    }
    log_str("[cp_p2] mc_unix listening on @cp_s111\n");

    for (;;) {
        int c = real_accept(s, NULL, NULL);
        if (c < 0) continue;
        if (!unix_peer_allowed(c)) {
            log_str("[cp_p2] mc_unix rejected peer (not externaldisplay)\n");
            real_close(c);
            continue;
        }
        set_viewer_socket_options(c);
        pthread_mutex_lock(&g_viewer_lock);
        if (g_mc_fd >= 0) real_close(g_mc_fd);
        g_mc_fd = c;
        if (g_sps_pps_len > 0) {
            uint8_t hdr[5] = {
                (uint8_t)(g_sps_pps_len >> 24), (uint8_t)(g_sps_pps_len >> 16),
                (uint8_t)(g_sps_pps_len >> 8), (uint8_t)g_sps_pps_len, 1
            };
            send_all(g_mc_fd, hdr, 5);
            send_all(g_mc_fd, g_sps_pps, g_sps_pps_len);
        }
        int replayed = g_gop_count;
        size_t replay_bytes = g_gop_len;
        if (g_gop_count > 0) mc_send_gop_locked(g_mc_fd);
        pthread_mutex_unlock(&g_viewer_lock);
        char msg[96];
        int n = snprintf(msg, sizeof(msg), "[cp_p2] mc_unix connected; replayed %d NALs, %u bytes since IDR\n",
                         replayed, (unsigned)replay_bytes);
        if (n > 0) log_raw(msg, (size_t)n);
    }
    return NULL;
}

static void write_annexb_avcc_config(const uint8_t *avcc, size_t len) {
    /* avcC: [0]=1, [1..3]=profile/compat/level, [4]=lenMinus1, [5]=numSPS & 0x1f */
    if (len < 8) return;
    static const uint8_t sc[4] = {0, 0, 0, 1};
    size_t pos = 5;
    uint8_t num_sps = avcc[pos++] & 0x1f;
    size_t sp_off = 0;
    for (uint8_t i = 0; i < num_sps && pos + 2 <= len; i++) {
        uint16_t slen = ((uint16_t)avcc[pos] << 8) | avcc[pos + 1];
        pos += 2;
        if (pos + slen <= len) {
            if (sp_off + 4 + slen <= sizeof(g_sps_pps)) {
                memcpy(g_sps_pps + sp_off, sc, 4);
                memcpy(g_sps_pps + sp_off + 4, avcc + pos, slen);
                sp_off += 4 + slen;
            }
        }
        pos += slen;
    }
    if (pos < len) {
        uint8_t num_pps = avcc[pos++];
        for (uint8_t i = 0; i < num_pps && pos + 2 <= len; i++) {
            uint16_t plen = ((uint16_t)avcc[pos] << 8) | avcc[pos + 1];
            pos += 2;
            if (pos + plen <= len) {
                if (sp_off + 4 + plen <= sizeof(g_sps_pps)) {
                    memcpy(g_sps_pps + sp_off, sc, 4);
                    memcpy(g_sps_pps + sp_off + 4, avcc + pos, plen);
                    sp_off += 4 + plen;
                }
            }
            pos += plen;
        }
    }
    pthread_mutex_lock(&g_viewer_lock);
    g_sps_pps_len = sp_off;
    pthread_mutex_unlock(&g_viewer_lock);
    if (sp_off > 0) {
        mc_send_packet(1, g_sps_pps, sp_off);
    }
}

static void write_annexb_frame(const uint8_t *data, size_t len) {
    static const uint8_t sc[4] = {0, 0, 0, 1};
    size_t pos = 0;
    while (pos + 4 <= len) {
        uint32_t nlen = ((uint32_t)data[pos] << 24) | ((uint32_t)data[pos + 1] << 16) |
                        ((uint32_t)data[pos + 2] << 8) | data[pos + 3];
        pos += 4;
        if (nlen == 0 || pos + nlen > len) break;
        if (4 + nlen <= 131072) {
            static uint8_t pkt[131072];
            memcpy(pkt, sc, 4);
            memcpy(pkt + 4, data + pos, nlen);
            gop_append_nalu(pkt, 4 + nlen, (data[pos] & 0x1f) == 5);
            mc_send_packet(0, pkt, 4 + nlen);
        }
        pos += nlen;
    }
}

static int g_stream111_gen = 0;
static int g_active_ctrl_fd = -1;

static void *stream111_client_thread(void *arg) {
    int c = (int)(intptr_t)arg;
    int my_gen = g_stream111_gen;
    log_str("[cp_p2] stream111 client connected!\n");
    pthread_mutex_lock(&g_viewer_lock);
    g_gop_len = 0;
    g_gop_count = 0;
    pthread_mutex_unlock(&g_viewer_lock);

    uint8_t aes_ctx[512];
    int aes_ready = 0;
    uint8_t hdr[128];
    uint8_t *payload = malloc(1024 * 1024);
    int logged_dec = 0;

    struct timeval tv = {3, 0};
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    while (payload && g_stream111_gen == my_gen) {
        if (read_exact(c, hdr, 128) < 0) {
            if (g_stream111_gen != my_gen) break;
            continue;
        }
        uint32_t plen = (uint32_t)hdr[0] | ((uint32_t)hdr[1] << 8) |
                        ((uint32_t)hdr[2] << 16) | ((uint32_t)hdr[3] << 24);
        uint8_t opcode = hdr[4];
        if (plen > 1024 * 1024) break;
        if (plen > 0 && read_exact(c, payload, plen) < 0) break;

        if (opcode == 0x01) {
            log_str("[cp_p2] s111 got AVCC config!\n");
            pthread_mutex_lock(&g_viewer_lock);
            g_gop_len = 0;
            g_gop_count = 0;
            pthread_mutex_unlock(&g_viewer_lock);
            write_annexb_avcc_config(payload, plen);
        } else if (opcode == 0x00 && plen > 0) {
            if (!aes_ready) {
                /* Wait as long as it takes: AES-CTR runs over the whole stream, so a frame
                 * dropped before the key exists puts every later frame out of step. The
                 * master key arrives with the main screen's stream, which can come 30+ s
                 * after stream 111 when jmcs starts at boot. Blocking here only holds the
                 * TCP stream back. */
                if (!(g_master_ready && g_s111_id_ready))
                    log_str("[cp_p2] s111 waiting for the master key\n");
                while (!(g_master_ready && g_s111_id_ready) && g_stream111_gen == my_gen)
                    usleep(KEY_WAIT_POLL_US);
                if (g_master_ready && g_s111_id_ready && g_jmcs_base) {
                    uint8_t k16[16], iv16[16];
                    fn_derive_screen_t fn = (fn_derive_screen_t)(uintptr_t)((g_jmcs_base + OFF_DERIVE_SCREEN) | 1u);
                    fn(g_master_key, g_master_len, g_s111_stream_id, k16, iv16);
                    fn_aes_init_t ainit = (fn_aes_init_t)(uintptr_t)(g_jmcs_base + OFF_AES_CTR_INIT);
                    ainit(aes_ctx, k16, iv16);
                    wipe(k16, sizeof(k16));
                    wipe(iv16, sizeof(iv16));
                    aes_ready = 1;
                    log_str("[cp_p2] s111 AES-CTR key derived!\n");
                }
            }
            if (aes_ready) {
                fn_aes_upd_t aupd = (fn_aes_upd_t)(uintptr_t)(g_jmcs_base + OFF_AES_CTR_UPD);
                aupd(aes_ctx, payload, plen, payload);
                if (!logged_dec) {
                    logged_dec = 1;
                    char msg[128];
                    /* Structure-only sanity check (carl0sra1n's frame0 test): a correct
                     * key gives a plausible AVCC NAL length and NAL type (slice
                     * 1/5, SEI 6 or AUD 9); random values mean the key or offsets are wrong. */
                    uint32_t nal_len = plen >= 5
                        ? ((uint32_t)payload[0] << 24) | ((uint32_t)payload[1] << 16) |
                          ((uint32_t)payload[2] << 8) | payload[3]
                        : 0;
                    unsigned nal_type = plen >= 5 ? (payload[4] & 0x1fu) : 0;
                    int n = snprintf(msg, sizeof(msg),
                                     "[cp_p2] s111 frame0 len=%u nal_len=%u nal_type=%u %s\n",
                                     (unsigned)plen, (unsigned)nal_len, nal_type,
                                     (nal_len > 0 && nal_len + 4 <= plen && (nal_type == 1 || nal_type == 5 || nal_type == 6 || nal_type == 9))
                                         ? "DECRYPT_OK" : "DECRYPT_SUSPECT");
                    if (n > 0) log_raw(msg, (size_t)n);
                }
                write_annexb_frame(payload, plen);
            }
        }
    }
    free(payload);
    wipe(aes_ctx, sizeof(aes_ctx));
    real_close(c);
    pthread_mutex_lock(&g_viewer_lock);
    if (g_stream111_gen == my_gen) {
        if (g_mc_fd >= 0) { real_close(g_mc_fd); g_mc_fd = -1; }
        g_sps_pps_len = 0;
        g_gop_len = 0;
        g_gop_count = 0;
    }
    pthread_mutex_unlock(&g_viewer_lock);
    log_str("[cp_p2] stream111 client disconnected\n");
    return NULL;
}

static void *stream111_thread(void *arg) {
    (void)arg;
    int s = socket(AF_INET6, SOCK_STREAM, 0);
    if (s < 0) {
        log_str("[cp_p2] stream111 socket() failed\n");
        return NULL;
    }
    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    int v6only = 0;
    setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, &v6only, sizeof(v6only));
    /* Set before listen() so accepted sockets inherit it and advertise a wide window. */
    int rcvbuf = S111_RCVBUF_BYTES;
    if (setsockopt(s, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf)) != 0)
        log_str("[cp_p2] stream111 SO_RCVBUF not applied; using kernel default\n");

    struct sockaddr_in6 addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin6_family = AF_INET6;
    addr.sin6_port = htons(50111);
    addr.sin6_addr = in6addr_any;

    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) < 0 || listen(s, 4) < 0) {
        log_str("[cp_p2] stream111 bind/listen failed\n");
        real_close(s);
        return NULL;
    }
    log_str("[cp_p2] stream111 listening on [::]:50111 (control peer only)\n");

    for (;;) {
        int c = real_accept(s, NULL, NULL);
        if (c < 0) continue;
        struct in6_addr peer;
        if (!g_ctrl_peer_ok || peer_in6(c, &peer) != 0 ||
            memcmp(&peer, &g_ctrl_peer, sizeof(peer)) != 0) {
            log_str("[cp_p2] stream111 rejected connection from non-CarPlay peer\n");
            real_close(c);
            continue;
        }
        g_stream111_gen++;
        pthread_t cth;
        if (pthread_create(&cth, NULL, stream111_client_thread, (void *)(intptr_t)c) == 0) {
            pthread_detach(cth);
        } else {
            real_close(c);
        }
    }
    return NULL;
}

static void ensure_stream111_listener(void) {
    pthread_mutex_lock(&g_lock);
    if (!g_stream111_started) {
        g_stream111_started = 1;
        pthread_t th;
        if (pthread_create(&th, NULL, stream111_thread, NULL) == 0) {
            pthread_detach(th);
        }
    }
    if (!g_viewer_started) {
        g_viewer_started = 1;
        pthread_t uth;
        if (pthread_create(&uth, NULL, mc_unix_thread, NULL) == 0) {
            pthread_detach(uth);
        }
    }
    pthread_mutex_unlock(&g_lock);
}

static uint64_t parse_stream_id_from_bplist(const uint8_t *bp, size_t len) {
    for (size_t i = 0; i + 13 < len; i++) {
        if (memcmp(bp + i, "uuid", 4) == 0 && bp[i + 4] == 0x13) {
            uint64_t v = 0;
            for (int k = 0; k < 8; k++) v = (v << 8) | bp[i + 5 + k];
            return v;
        }
    }
    const char *u = "0b60dd42-8596-4d5d-bf4f-42feeef1ea4e";
    for (size_t i = 0; i + 36 < len; i++) {
        if (memcmp(bp + i, u, 36) == 0) {
            size_t end = (i + 36 + 16 < len) ? (i + 36 + 16) : (len - 9);
            for (size_t j = i + 36; j <= end && j + 8 < len; j++) {
                if (bp[j] == 0x13) {
                    uint64_t v = 0;
                    for (int k = 0; k < 8; k++) v = (v << 8) | bp[j + 1 + k];
                    return v;
                }
            }
        }
    }
    return 0;
}

static void patch_live_hid_uuids(const uint8_t *orig, size_t orig_len, uint8_t *ovr, size_t ovr_len) {
    static const char *const kPlaceholders[3] = {
        "fb77efe3-9dc1-4744-94d3-8071c8d6711d",
        "2ab11530-c340-4de5-b667-25a7580b44b7",
        "4dc534e3-a846-4ab5-a307-9cd0aa04a4ca"
    };
    static const char *kDisp0 = "e5f7a68d-7b0f-4305-984b-974f677a150b";
    int found = 0;
    for (size_t i = 0; i + 39 <= orig_len && found < 3; i++) {
        if (orig[i] == 0x5f && orig[i + 1] == 0x10 && orig[i + 2] == 0x24) {
            const uint8_t *u = orig + i + 3;
            if (u[8] == '-' && u[13] == '-' && u[18] == '-' && u[23] == '-' &&
                memcmp(u, kDisp0, 36) != 0) {
                for (size_t j = 0; j + 36 <= ovr_len; j++) {
                    if (memcmp(ovr + j, kPlaceholders[found], 36) == 0) {
                        memcpy(ovr + j, u, 36);
                        break;
                    }
                }
                found++;
                i += 38;
            }
        }
    }
}

static ssize_t send_with_new_body(int sockfd, const uint8_t *orig_pkt, size_t orig_len,
                                  size_t body_off, const uint8_t *new_body, size_t new_body_len,
                                  int is_send, int flags) {
    char new_hdr[2048];
    if (body_off >= sizeof(new_hdr)) return -1;

    const char *cl = NULL;
    for (size_t j = 0; j + 15 < body_off; j++) {
        if (strncasecmp((const char *)orig_pkt + j, "Content-Length:", 15) == 0) {
            cl = (const char *)orig_pkt + j;
            break;
        }
    }
    if (!cl) return -1;

    size_t prefix = (size_t)(cl - (const char *)orig_pkt);
    const char *eol = strstr(cl, "\r\n");
    if (!eol || (size_t)(eol - (const char *)orig_pkt) >= body_off) return -1;

    size_t suffix_off = (size_t)(eol - (const char *)orig_pkt);
    size_t suffix_len = body_off - suffix_off;
    int hl = snprintf(new_hdr, sizeof(new_hdr), "%.*sContent-Length: %u%.*s",
                      (int)prefix, (const char *)orig_pkt,
                      (unsigned)new_body_len,
                      (int)suffix_len, (const char *)orig_pkt + suffix_off);
    if (hl <= 0 || (size_t)hl + new_body_len >= 20480) return -1;

    uint8_t combined[20480];
    memcpy(combined, new_hdr, (size_t)hl);
    memcpy(combined + hl, new_body, new_body_len);
    ssize_t sent = is_send
        ? real_send(sockfd, combined, (size_t)hl + new_body_len, flags)
        : real_write(sockfd, combined, (size_t)hl + new_body_len);
    return (sent > 0) ? (ssize_t)orig_len : sent;
}

static void handle_rx(int sockfd, const uint8_t *p, size_t r) {
    if (r >= 9 && memcmp(p, "GET /info", 9) == 0) {
        pthread_mutex_lock(&g_lock);
        g_expect_info_resp[sockfd] = 1;
        pthread_mutex_unlock(&g_lock);
    } else if (r >= 6 && memcmp(p, "SETUP ", 6) == 0) {
        if (mem_find(p, r, "updateSessionRequest")) {
            g_derive_hooked = 0;
            g_master_ready = 0;
            if (!install_derive_hook()) {
                log_str("[cp_p2] derive hook unavailable -> stock single-screen session\n");
                return;
            }
            pthread_mutex_lock(&g_lock);
            g_allow_dual[sockfd] = 1;
            g_expect_setup1_resp[sockfd] = 1;
            pthread_mutex_unlock(&g_lock);
        } else if (g_allow_dual[sockfd] && mem_find(p, r, "0b60dd42-8596-4d5d-bf4f-42feeef1ea4e")) {
            g_active_ctrl_fd = sockfd;
            g_ctrl_peer_ok = (peer_in6(sockfd, &g_ctrl_peer) == 0);
            if (!g_ctrl_peer_ok) log_str("[cp_p2] control peer unknown; stream111 will refuse all\n");
            ensure_stream111_listener();
            for (size_t i = 0; i + 8 <= r; i++) {
                if (memcmp(p + i, "bplist00", 8) == 0) {
                    uint64_t sid = 0;
                    if (bplist_stream_connection_id(p + i, r - i, &sid) == 0) {
                        g_s111_stream_id = sid;
                        log_str("[cp_p2] s111 streamConnectionID read by key\n");
                    } else {
                        g_s111_stream_id = parse_stream_id_from_bplist(p + i, r - i);
                        log_str("[cp_p2] s111 streamConnectionID via upstream heuristic\n");
                    }
                    g_s111_id_ready = 1;
                    break;
                }
            }
            pthread_mutex_lock(&g_lock);
            g_expect_setup111_resp[sockfd] = 1;
            pthread_mutex_unlock(&g_lock);
        }
    } else if (r >= 13 && memcmp(p, "POST /command", 13) == 0 && mem_find(p, r, "suggestUI")) {
        int cseq = -1;
        for (size_t i = 0; i + 6 < r; i++) {
            if (strncasecmp((const char *)p + i, "CSeq:", 5) == 0) {
                cseq = atoi((const char *)p + i + 5);
                break;
            }
        }
        int stock = access(SUGGESTUI_STOCK_PATH, F_OK) == 0;
        log_str(stock ? "[cp_p2] suggestUI request (override off: stock reply passes)\n"
                      : "[cp_p2] suggestUI request\n");
        if (!stock) {
            pthread_mutex_lock(&g_lock);
            g_expect_suggestui_resp[sockfd] = 1;
            g_suggestui_cseq[sockfd] = cseq;
            pthread_mutex_unlock(&g_lock);
        }
    }
}

static ssize_t handle_tx_override(int sockfd, const uint8_t *p, size_t len, int is_send, int flags) {

    if (g_expect_setup1_resp[sockfd]) {
        for (size_t i = 0; i + 8 <= len; i++) {
            if (memcmp(p + i, "bplist00", 8) == 0) {
                const uint8_t *bp = p + i;
                size_t bplen = len - i;
                uint64_t ev = 0, tm = 0;
                size_t n_ev = 0, n_tm = 0;
                int ports_ok = access(INFO_OVERRIDE_PATH, R_OK) == 0 &&
                    bplist_dict_get_uint(bp, bplen, "eventPort", &ev, &n_ev) == 0 &&
                    bplist_dict_get_uint(bp, bplen, "timingPort", &tm, &n_tm) == 0 &&
                    n_ev == 2 && ev > 0 && ev <= 0xffff && tm > 0 && tm <= 0xffff;
                if (!ports_ok && access(INFO_OVERRIDE_PATH, R_OK) == 0) {
                    log_str("[cp_p2] SETUP1 reply not the expected {eventPort,timingPort}; left stock\n");
                }
                if (ports_ok) {
                    {
                        /* kSetup1Template: bytes 78-79 = eventPort, 81-82 = timingPort (int16 BE). */
                        uint8_t patched[124];
                        memcpy(patched, kSetup1Template, sizeof(patched));
                        patched[78] = (uint8_t)(ev >> 8);
                        patched[79] = (uint8_t)ev;
                        patched[81] = (uint8_t)(tm >> 8);
                        patched[82] = (uint8_t)tm;
                        ssize_t res = send_with_new_body(sockfd, p, len, i, patched, sizeof(patched), is_send, flags);
                        if (res >= 0) {
                            log_str("[cp_p2] OVERRODE SETUP1 with enabledFeatures=[altScreen]!\n");
                            pthread_mutex_lock(&g_lock);
                            g_expect_setup1_resp[sockfd] = 0;
                            pthread_mutex_unlock(&g_lock);
                            return res;
                        }
                    }
                }
                pthread_mutex_lock(&g_lock);
                g_expect_setup1_resp[sockfd] = 0;
                pthread_mutex_unlock(&g_lock);
                break;
            }
        }
    }

    if (g_expect_suggestui_resp[sockfd]) {
        int cseq = g_suggestui_cseq[sockfd];
        pthread_mutex_lock(&g_lock);
        g_expect_suggestui_resp[sockfd] = 0;
        pthread_mutex_unlock(&g_lock);
        if (mem_find(p, len, "422")) {
            char hdr[256];
            int hl = snprintf(hdr, sizeof(hdr),
                              "RTSP/1.0 200 OK\r\nContent-Length: 42\r\n"
                              "Content-Type: application/x-apple-binary-plist\r\n"
                              "Server: AirTunes/210.81\r\nCSeq: %d\r\n\r\n", cseq);
            if (hl > 0 && (size_t)hl + 42 < 512) {
                uint8_t out[512];
                memcpy(out, hdr, (size_t)hl);
                memcpy(out + hl, kEmptyDictBplist, 42);
                ssize_t sent = is_send
                    ? real_send(sockfd, out, (size_t)hl + 42, flags)
                    : real_write(sockfd, out, (size_t)hl + 42);
                log_str("[cp_p2] OVERRODE suggestUI 422 -> 200 OK!\n");
                return (sent > 0) ? (ssize_t)len : sent;
            }
        }
    }

    if (g_expect_setup111_resp[sockfd]) {
        for (size_t i = 0; i + 8 <= len; i++) {
            if (memcmp(p + i, "bplist00", 8) == 0) {
                ssize_t res = send_with_new_body(sockfd, p, len, i,
                                                 kSetup111Template, sizeof(kSetup111Template),
                                                 is_send, flags);
                pthread_mutex_lock(&g_lock);
                g_expect_setup111_resp[sockfd] = 0;
                pthread_mutex_unlock(&g_lock);
                if (res >= 0) {
                    log_str("[cp_p2] OVERRODE SETUP111 with dataPort=50111!\n");
                    return res;
                }
                break;
            }
        }
    }

    if (!g_expect_info_resp[sockfd]) return -1;

    for (size_t i = 0; i + 8 <= len; i++) {
        if (memcmp(p + i, "bplist00", 8) == 0) {
            /* One-time capture for gen_info_override.py; stops once an override exists. */
            if (access(INFO_OVERRIDE_PATH, F_OK) != 0) {
                dump_file(INFO_ORIG_PATH, p + i, len - i);
                log_str("[cp_p2] captured stock /info to cp_info_orig.bin\n");
            }

            static uint8_t ovr[16384];
            int ovr_len = g_allow_dual[sockfd]
                ? read_override_file(INFO_OVERRIDE_PATH, ovr, sizeof(ovr))
                : -1;
            if (ovr_len > 8 && memcmp(ovr, "bplist00", 8) == 0) {
                patch_live_hid_uuids(p + i, len - i, ovr, (size_t)ovr_len);
                ssize_t res = send_with_new_body(sockfd, p, len, i, ovr, (size_t)ovr_len, is_send, flags);
                if (res >= 0) {
                    log_str("[cp_p2] OVERRODE /info response!\n");
                    pthread_mutex_lock(&g_lock);
                    g_expect_info_resp[sockfd] = 0;
                    pthread_mutex_unlock(&g_lock);
                    return res;
                }
            }
            pthread_mutex_lock(&g_lock);
            g_expect_info_resp[sockfd] = 0;
            pthread_mutex_unlock(&g_lock);
            break;
        }
    }
    return -1;
}

__attribute__((constructor))
static void init_hook(void) {
    resolve_syms();
    /*
     * The wrapper preloads this library into jmcs only. jmcs starts helper processes every few
     * seconds; clearing the variable here keeps them from loading the hook too (each one
     * logged "loaded" and pushed real events out of the capped log).
     */
    unsetenv("LD_PRELOAD");
    char msg[96];
    int n = snprintf(msg, sizeof(msg), "[cp_p2] loaded pid=%d\n", (int)getpid());
    if (n > 0) log_raw(msg, (size_t)n);
    /* Now, while jmcs has a single thread. If its mapping is not found here, the firmware guard
     * is left unset so the screen hook can still look again later. */
    uintptr_t base = find_jmcs_base();
    if (base && firmware_verified()) cl_iap2_fix_install(base, log_str);
}

int accept(int sockfd, struct sockaddr *addr, socklen_t *addrlen) {
    resolve_syms();
    int cfd = real_accept(sockfd, addr, addrlen);
    if (cfd >= 0 && cfd < 1024) {
        struct sockaddr_storage ss;
        socklen_t sl = sizeof(ss);
        if (getsockname(sockfd, (struct sockaddr *)&ss, &sl) == 0) {
            uint16_t port = ntohs(((struct sockaddr_in *)&ss)->sin_port);
            if (port == 5000 || port == 7000) {
                pthread_mutex_lock(&g_lock);
                g_tracked_fd[cfd] = 1;
                g_expect_info_resp[cfd] = 0;
                g_expect_setup1_resp[cfd] = 0;
                g_expect_setup111_resp[cfd] = 0;
                g_allow_dual[cfd] = 0;
                pthread_mutex_unlock(&g_lock);
                char msg[96];
                int n = snprintf(msg, sizeof(msg), "[cp_p2] accept port=%u cfd=%d\n",
                                 (unsigned)port, cfd);
                if (n > 0) log_raw(msg, (size_t)n);
            }
        }
    }
    return cfd;
}

int close(int fd) {
    resolve_syms();
    if (fd >= 0 && fd < 1024) {
        int was_tracked = 0;
        pthread_mutex_lock(&g_lock);
        was_tracked = g_tracked_fd[fd];
        g_tracked_fd[fd] = 0;
        g_expect_info_resp[fd] = 0;
        g_expect_setup1_resp[fd] = 0;
        g_expect_setup111_resp[fd] = 0;
        g_expect_suggestui_resp[fd] = 0;
        g_allow_dual[fd] = 0;
        pthread_mutex_unlock(&g_lock);
        if (was_tracked && fd == g_active_ctrl_fd) {
            g_active_ctrl_fd = -1;
            g_stream111_gen++;
            pthread_mutex_lock(&g_viewer_lock);
            if (g_mc_fd >= 0) { real_close(g_mc_fd); g_mc_fd = -1; }
            g_sps_pps_len = 0;
            g_gop_len = 0;
            g_gop_count = 0;
            pthread_mutex_unlock(&g_viewer_lock);
            g_ctrl_peer_ok = 0;
            g_master_ready = 0;
            wipe(g_master_key, sizeof(g_master_key));
            g_master_len = 0;
            log_str("[cp_p2] control socket closed -> reset stream111\n");
        }
    }
    return real_close(fd);
}

ssize_t recv(int sockfd, void *buf, size_t len, int flags) {
    resolve_syms();
    ssize_t r = real_recv(sockfd, buf, len, flags);
    if (r > 0 && sockfd >= 0 && sockfd < 1024 && g_tracked_fd[sockfd]) {
        handle_rx(sockfd, (const uint8_t *)buf, (size_t)r);
    }
    return r;
}

ssize_t read(int fd, void *buf, size_t count) {
    resolve_syms();
    ssize_t r = real_read(fd, buf, count);
    if (r > 0 && fd >= 0 && fd < 1024 && g_tracked_fd[fd]) {
        handle_rx(fd, (const uint8_t *)buf, (size_t)r);
    }
    return r;
}

ssize_t send(int sockfd, const void *buf, size_t len, int flags) {
    resolve_syms();
    if (len > 0 && sockfd >= 0 && sockfd < 1024 && g_tracked_fd[sockfd]) {
        ssize_t ovr = handle_tx_override(sockfd, (const uint8_t *)buf, len, 1, flags);
        if (ovr >= 0) return ovr;
    }
    return real_send(sockfd, buf, len, flags);
}

ssize_t write(int fd, const void *buf, size_t count) {
    resolve_syms();
    if (count > 0 && fd >= 0 && fd < 1024 && g_tracked_fd[fd]) {
        ssize_t ovr = handle_tx_override(fd, (const uint8_t *)buf, count, 0, 0);
        if (ovr >= 0) return ovr;
    }
    return real_write(fd, buf, count);
}

ssize_t writev(int fd, const struct iovec *iov, int iovcnt) {
    resolve_syms();
    if (iovcnt > 0 && fd >= 0 && fd < 1024 && g_tracked_fd[fd]) {
        size_t total = 0;
        for (int i = 0; i < iovcnt; i++) total += iov[i].iov_len;
        if (total > 0 && total < 20480) {
            uint8_t flat[20480];
            size_t off = 0;
            for (int i = 0; i < iovcnt; i++) {
                memcpy(flat + off, iov[i].iov_base, iov[i].iov_len);
                off += iov[i].iov_len;
            }
            ssize_t ovr = handle_tx_override(fd, flat, total, 0, 0);
            if (ovr >= 0) return ovr;
        }
    }
    return real_writev(fd, iov, iovcnt);
}
