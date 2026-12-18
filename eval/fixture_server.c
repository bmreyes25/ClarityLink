/*
 * ClarityLink rendering fixture.
 *
 * Serves a synthetic Annex-B H.264 clip on the abstract socket @cp_s111 in the
 * exact framing the jmcs hook uses ([u32 BE len][u8 isConfig][00 00 00 01 NAL]),
 * so the Xposed module's Display 1 path (windows, MediaCodec, nav-page hide and
 * restore) can be evaluated with no jmcs, no iPhone, no CarPlay keys and no
 * native interception. It refuses to run if @cp_s111 is already bound (i.e. the
 * hook is active), and only serves the externaldisplay process (or root).
 *
 * Usage (as root on the head unit):
 *   fixture_server <clip.h264> [fps=30] [seconds=60]
 * Build with -DFIXTURE_HOST_TEST for the offline parser check on the Mac.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MAX_CLIP_BYTES (16 * 1024 * 1024)
#define MAX_NALS 65536
#define NAL_SLICE 1
#define NAL_IDR 5
#define NAL_SEI 6
#define NAL_SPS 7
#define NAL_PPS 8
#define NAL_AUD 9
#define CONFIG_MAX 512

typedef struct {
    const uint8_t *data; /* NAL payload, without start code */
    size_t len;
    int type;
} Nal;

typedef struct {
    uint8_t *buf;
    size_t len;
    Nal nals[MAX_NALS];
    int nal_count;
    uint8_t config[CONFIG_MAX]; /* start-code-prefixed SPS + PPS */
    size_t config_len;
    int frame_count;
    int idr_count;
} Clip;

static int load_file(const char *path, Clip *clip) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    clip->buf = malloc(MAX_CLIP_BYTES);
    if (!clip->buf) { fclose(f); return -1; }
    clip->len = fread(clip->buf, 1, MAX_CLIP_BYTES, f);
    int too_big = !feof(f);
    fclose(f);
    if (too_big || clip->len == 0) return -1;
    return 0;
}

/* Returns offset of the next start code at or after pos (len if none); sets *sc_len. */
static size_t find_start_code(const uint8_t *b, size_t len, size_t pos, size_t *sc_len) {
    for (size_t i = pos; i + 3 <= len; i++) {
        if (b[i] == 0 && b[i + 1] == 0) {
            if (b[i + 2] == 1) { *sc_len = 3; return i; }
            if (i + 4 <= len && b[i + 2] == 0 && b[i + 3] == 1) { *sc_len = 4; return i; }
        }
    }
    *sc_len = 0;
    return len;
}

static int append_config(Clip *clip, const Nal *n) {
    if (clip->config_len + 4 + n->len > CONFIG_MAX) return -1;
    static const uint8_t sc[4] = {0, 0, 0, 1};
    memcpy(clip->config + clip->config_len, sc, 4);
    memcpy(clip->config + clip->config_len + 4, n->data, n->len);
    clip->config_len += 4 + n->len;
    return 0;
}

/*
 * Splits the clip into NAL units. The first SPS and PPS form the config
 * packet; later SPS/PPS/AUD/SEI units are dropped (the hook delivers parameter
 * sets only as config). Every slice NAL counts as one frame (single-slice
 * encode, checked offline against ffprobe).
 */
static int parse_clip(Clip *clip) {
    size_t sc_len;
    size_t pos = find_start_code(clip->buf, clip->len, 0, &sc_len);
    int have_sps = 0, have_pps = 0;
    while (pos < clip->len) {
        size_t start = pos + sc_len;
        size_t next_sc;
        size_t next = find_start_code(clip->buf, clip->len, start, &next_sc);
        size_t end = next;
        while (end > start && clip->buf[end - 1] == 0) end--; /* trailing zero bytes */
        if (end > start) {
            Nal n = {clip->buf + start, end - start, clip->buf[start] & 0x1f};
            if (n.type == NAL_SPS && !have_sps) { if (append_config(clip, &n)) return -1; have_sps = 1; }
            else if (n.type == NAL_PPS && !have_pps) { if (append_config(clip, &n)) return -1; have_pps = 1; }
            else if (n.type == NAL_SLICE || n.type == NAL_IDR) {
                if (clip->nal_count >= MAX_NALS) return -1;
                clip->nals[clip->nal_count++] = n;
                clip->frame_count++;
                if (n.type == NAL_IDR) clip->idr_count++;
            }
        }
        pos = next;
        sc_len = next_sc;
    }
    if (!have_sps || !have_pps || clip->frame_count == 0) return -1;
    if (clip->nals[0].type != NAL_IDR) return -1; /* must start on a keyframe to loop cleanly */
    return 0;
}

#ifdef FIXTURE_HOST_TEST
int main(int argc, char **argv) {
    static Clip clip;
    if (argc < 2 || load_file(argv[1], &clip) || parse_clip(&clip)) {
        fprintf(stderr, "parse failed\n");
        return 1;
    }
    printf("config_bytes=%zu frames=%d idr=%d first_type=%d config_first_type=%d\n",
           clip.config_len, clip.frame_count, clip.idr_count, clip.nals[0].type,
           clip.config[4] & 0x1f);
    return 0;
}
#else
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_NAME "cp_s111"
#define CLUSTER_APP_DATA_DIR "/data/data/com.mitsubishielectric.ada.app.externaldisplay"
#define NSEC_PER_SEC 1000000000LL

static int send_all(int fd, const uint8_t *p, size_t n) {
    while (n > 0) {
        ssize_t w = send(fd, p, n, MSG_NOSIGNAL);
        if (w <= 0) return -1;
        p += w;
        n -= (size_t)w;
    }
    return 0;
}

static int send_packet(int fd, int is_config, const uint8_t *nal, size_t len, int with_sc) {
    size_t total = len + (with_sc ? 4 : 0);
    uint8_t hdr[9] = {(uint8_t)(total >> 24), (uint8_t)(total >> 16), (uint8_t)(total >> 8),
                      (uint8_t)total, (uint8_t)(is_config ? 1 : 0), 0, 0, 0, 1};
    if (send_all(fd, hdr, with_sc ? 9 : 5)) return -1;
    return send_all(fd, nal, len);
}

static int peer_allowed(int c) {
    struct ucred cred;
    socklen_t cl = sizeof(cred);
    struct stat st;
    if (getsockopt(c, SOL_SOCKET, SO_PEERCRED, &cred, &cl) != 0) return 0;
    if (cred.uid == 0) return 1;
    return stat(CLUSTER_APP_DATA_DIR, &st) == 0 && cred.uid == st.st_uid;
}

static long long now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * NSEC_PER_SEC + ts.tv_nsec;
}

static void sleep_until(long long t) {
    long long d = t - now_ns();
    if (d <= 0) return;
    struct timespec ts = {(time_t)(d / NSEC_PER_SEC), (long)(d % NSEC_PER_SEC)};
    nanosleep(&ts, NULL);
}

/* Sender-side timing: how late each frame left versus its schedule. */
#define LATE_NS (10LL * 1000000LL)
typedef struct {
    long long max_late_ns;
    long late_frames; /* sent more than 10 ms behind schedule */
    long loops;       /* times the clip wrapped back to its start */
} SendStats;

/* Streams frames to one client until the deadline or a send error. Returns frames sent. */
static long stream_to(int c, const Clip *clip, int fps, long long deadline, SendStats *st) {
    memset(st, 0, sizeof(*st));
    if (send_packet(c, 1, clip->config, clip->config_len, 0)) return 0;
    long long interval = NSEC_PER_SEC / fps;
    long long next = now_ns();
    long sent = 0;
    for (int i = 0; now_ns() < deadline; i = (i + 1) % clip->frame_count) {
        long long late = now_ns() - next;
        if (late > st->max_late_ns) st->max_late_ns = late;
        if (late > LATE_NS) st->late_frames++;
        if (i == 0 && sent > 0) st->loops++;
        const Nal *n = &clip->nals[i];
        if (send_packet(c, 0, n->data, n->len, 1)) break;
        sent++;
        next += interval;
        sleep_until(next);
    }
    return sent;
}

int main(int argc, char **argv) {
    static Clip clip;
    if (argc < 2) {
        fprintf(stderr, "usage: %s <clip.h264> [fps=30] [seconds=60]\n", argv[0]);
        return 2;
    }
    int fps = argc > 2 ? atoi(argv[2]) : 30;
    int seconds = argc > 3 ? atoi(argv[3]) : 60;
    if (fps < 1 || fps > 60 || seconds < 1 || seconds > 3600) {
        fprintf(stderr, "fps must be 1..60 and seconds 1..3600\n");
        return 2;
    }
    if (load_file(argv[1], &clip) || parse_clip(&clip)) {
        fprintf(stderr, "cannot load a valid Annex-B clip from %s\n", argv[1]);
        return 1;
    }

    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    memcpy(addr.sun_path + 1, SOCKET_NAME, strlen(SOCKET_NAME));
    socklen_t alen = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + strlen(SOCKET_NAME));
    if (s < 0 || bind(s, (struct sockaddr *)&addr, alen) != 0 || listen(s, 1) != 0) {
        fprintf(stderr, "cannot bind @%s (%s): is the jmcs hook active? Refusing.\n",
                SOCKET_NAME, strerror(errno));
        return 1;
    }
    printf("serving %d frames (%d IDR) at %d fps for %d s on @%s\n",
           clip.frame_count, clip.idr_count, fps, seconds, SOCKET_NAME);
    fflush(stdout);

    long long start = now_ns();
    long long deadline = start + (long long)seconds * NSEC_PER_SEC;
    long total = 0;
    int sessions = 0;
    while (now_ns() < deadline) {
        struct timeval tv = {1, 0};
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        int c = accept(s, NULL, NULL);
        if (c < 0) continue; /* timeout: re-check deadline */
        if (!peer_allowed(c)) {
            printf("rejected non-externaldisplay peer\n");
            close(c);
            continue;
        }
        sessions++;
        long long t0 = now_ns();
        SendStats st;
        long sent = stream_to(c, &clip, fps, deadline, &st);
        double secs = (double)(now_ns() - t0) / NSEC_PER_SEC;
        printf("session %d: sent %ld frames in %.1f s (%.2f fps); sender max late %lld ms, "
               "frames >10 ms late %ld, clip loops %ld\n",
               sessions, sent, secs, secs > 0 ? sent / secs : 0.0,
               st.max_late_ns / 1000000LL, st.late_frames, st.loops);
        fflush(stdout);
        total += sent;
        close(c); /* end of stream: the module restores the factory page */
    }
    close(s);
    printf("done: %d session(s), %ld frames\n", sessions, total);
    return 0;
}
#endif
