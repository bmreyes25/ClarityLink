/* Project-owned ARMv7 API17 qualification probe for QEMU Binder v7 + networking.
 * Validates lo loopback UDP, dummy0 SIOCGIFHWADDR/SIOCGIFADDR/SIOCGIFFLAGS,
 * TCP listener/loopback round-trip, and /dev/binder protocol version == 7.
 */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define BINDER_VERSION _IOWR('b', 9, int32_t)

static int test_binder_v7(void) {
    int fd = open("/dev/binder", O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        fprintf(stderr, "FAIL binder open errno=%d (%s)\n", errno, strerror(errno));
        return -1;
    }
    int32_t ver = 0;
    if (ioctl(fd, BINDER_VERSION, &ver) != 0) {
        fprintf(stderr, "FAIL binder ioctl errno=%d (%s)\n", errno, strerror(errno));
        close(fd);
        return -1;
    }
    close(fd);
    if (ver != 7) {
        fprintf(stderr, "FAIL binder version=%d expected=7\n", ver);
        return -1;
    }
    printf("PASS binder_version=%d\n", ver);
    return 0;
}

static int test_loopback_udp(void) {
    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0) {
        fprintf(stderr, "FAIL udp socket errno=%d (%s)\n", errno, strerror(errno));
        return -1;
    }
    struct sockaddr_in sin;
    memset(&sin, 0, sizeof(sin));
    sin.sin_family = AF_INET;
    sin.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sin.sin_port = 0;
    if (bind(fd, (struct sockaddr *)&sin, sizeof(sin)) != 0) {
        fprintf(stderr, "FAIL udp bind 127.0.0.1 errno=%d (%s)\n", errno, strerror(errno));
        close(fd);
        return -1;
    }
    socklen_t len = sizeof(sin);
    if (getsockname(fd, (struct sockaddr *)&sin, &len) != 0) {
        fprintf(stderr, "FAIL udp getsockname errno=%d (%s)\n", errno, strerror(errno));
        close(fd);
        return -1;
    }
    if (connect(fd, (struct sockaddr *)&sin, len) != 0) {
        fprintf(stderr, "FAIL udp connect self errno=%d (%s)\n", errno, strerror(errno));
        close(fd);
        return -1;
    }
    const char ping = 0x5A;
    char pong = 0;
    if (send(fd, &ping, 1, 0) != 1 || recv(fd, &pong, 1, 0) != 1 || pong != ping) {
        fprintf(stderr, "FAIL udp loopback io errno=%d\n", errno);
        close(fd);
        return -1;
    }
    printf("PASS loopback_udp port=%u\n", (unsigned)ntohs(sin.sin_port));
    close(fd);
    return 0;
}

static int test_if_mac_and_ip(const char *ifname) {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        fprintf(stderr, "FAIL ioctl socket errno=%d\n", errno);
        return -1;
    }
    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname, IFNAMSIZ - 1);
    if (ioctl(fd, SIOCGIFFLAGS, &ifr) != 0) {
        fprintf(stderr, "FAIL %s SIOCGIFFLAGS errno=%d (%s)\n", ifname, errno, strerror(errno));
        close(fd);
        return -1;
    }
    if ((ifr.ifr_flags & (IFF_UP | IFF_RUNNING)) != (IFF_UP | IFF_RUNNING)) {
        fprintf(stderr, "FAIL %s flags=0x%x not UP|RUNNING\n", ifname, ifr.ifr_flags);
        close(fd);
        return -1;
    }
    unsigned flags = (unsigned short)ifr.ifr_flags;
    if (ioctl(fd, SIOCGIFHWADDR, &ifr) != 0) {
        fprintf(stderr, "FAIL %s SIOCGIFHWADDR errno=%d (%s)\n", ifname, errno, strerror(errno));
        close(fd);
        return -1;
    }
    unsigned char mac[6];
    memcpy(mac, ifr.ifr_hwaddr.sa_data, sizeof(mac));
    int nonzero = (mac[0] | mac[1] | mac[2] | mac[3] | mac[4] | mac[5]) != 0;
    if (!nonzero) {
        fprintf(stderr, "FAIL %s MAC is all zeros\n", ifname);
        close(fd);
        return -1;
    }
    if (ioctl(fd, SIOCGIFADDR, &ifr) != 0) {
        fprintf(stderr, "FAIL %s SIOCGIFADDR errno=%d (%s)\n", ifname, errno, strerror(errno));
        close(fd);
        return -1;
    }
    struct sockaddr_in *ip = (struct sockaddr_in *)&ifr.ifr_addr;
    if (ip->sin_addr.s_addr != inet_addr("192.0.2.1")) {
        fprintf(stderr, "FAIL unexpected test address\n");
        close(fd);
        return -1;
    }
    printf("PASS iface=%s mac=%02x:%02x:%02x:%02x:%02x:%02x ip=%s flags=0x%x\n",
           ifname, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5],
           inet_ntoa(ip->sin_addr), flags);
    close(fd);
    return 0;
}

static int test_tcp_listen_roundtrip(void) {
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    int cli = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0 || cli < 0) {
        if (srv >= 0) close(srv);
        if (cli >= 0) close(cli);
        return -1;
    }
    int one = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(srv, 4) != 0) {
        fprintf(stderr, "FAIL tcp bind/listen errno=%d\n", errno);
        close(srv);
        close(cli);
        return -1;
    }
    socklen_t len = sizeof(addr);
    if (getsockname(srv, (struct sockaddr *)&addr, &len) != 0) {
        close(srv);
        close(cli);
        return -1;
    }
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(cli, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        fprintf(stderr, "FAIL tcp connect errno=%d\n", errno);
        close(srv);
        close(cli);
        return -1;
    }
    int acc = accept(srv, NULL, NULL);
    if (acc < 0) {
        fprintf(stderr, "FAIL tcp accept errno=%d\n", errno);
        close(srv);
        close(cli);
        return -1;
    }
    const char msg[] = "CL_NET_OK";
    char buf[16];
    memset(buf, 0, sizeof(buf));
    if (send(cli, msg, sizeof(msg), 0) != (ssize_t)sizeof(msg) ||
        recv(acc, buf, sizeof(msg), MSG_WAITALL) != (ssize_t)sizeof(msg) ||
        memcmp(buf, msg, sizeof(msg)) != 0) {
        fprintf(stderr, "FAIL tcp payload mismatch\n");
        close(acc);
        close(srv);
        close(cli);
        return -1;
    }
    printf("PASS tcp_listen_roundtrip port=%u\n", (unsigned)ntohs(addr.sin_port));
    close(acc);
    close(srv);
    close(cli);
    return 0;
}

int main(int argc, char **argv) {
    alarm(10);
    const char *ifname = (argc > 1) ? argv[1] : "dummy0";
    if (test_binder_v7() != 0) return 1;
    if (test_loopback_udp() != 0) return 1;
    if (test_if_mac_and_ip(ifname) != 0) return 1;
    if (test_tcp_listen_roundtrip() != 0) return 1;
    printf("QEMU_NET_BINDER_QUALIFY_PASS iface=%s\n", ifname);
    return 0;
}
