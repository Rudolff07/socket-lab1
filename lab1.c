#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define IP "192.168.1.100"
#define PORT 8000

/* /proc/self/fd is a Linux interface to the current process's descriptors. */
static int show_fds(const char *title) {
    DIR *dir = opendir("/proc/self/fd");
    if (!dir) { perror("opendir"); return -1; }
    int scan_fd = dirfd(dir);
    if (scan_fd < 0) { perror("dirfd"); closedir(dir); return -1; }
    printf("\n%s\n", title);
    int ok = 0;
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            if (errno) { perror("readdir"); ok = -1; }
            break;
        }
        if (entry->d_name[0] == '.') continue;
        int fd = atoi(entry->d_name);
        if (fd == scan_fd) continue; /* Skip temporary scanner descriptor. */
        char target[4096];
        ssize_t size = readlinkat(scan_fd, entry->d_name, target, sizeof(target)-1);
        if (size < 0) { perror("readlinkat"); ok = -1; continue; }
        target[size] = '\0';
        printf("FD %d -> %s\n", fd, target);
    }
    if (closedir(dir) < 0) { perror("closedir"); ok = -1; }
    return ok;
}

static int close_socket(int fd) {
    if (close(fd) < 0) { perror("close"); return -1; }
    return 0;
}

/* Optional Linux-only demonstration when the variant IP is not local. */
static int configure_demo(int fd, int demo) {
    if (!demo) return 0;
#ifdef __linux__
    int on = 1;
    if (setsockopt(fd, IPPROTO_IP, IP_FREEBIND, &on, sizeof(on)) < 0) {
        perror("setsockopt(IP_FREEBIND)"); return -1;
    }
    return 0;
#else
    (void)fd;
    fprintf(stderr, "--freebind requires Linux\n"); return -1;
#endif
}

/* Attempt to bind a second TCP socket while the original is still open. */
static int check_conflict(const struct sockaddr_in *address, int demo) {
    int other = socket(AF_INET, SOCK_STREAM, 0);
    if (other < 0) { perror("socket (second)"); return -1; }
    if (configure_demo(other, demo) < 0) { close_socket(other); return -1; }
    int result = bind(other, (const struct sockaddr *)address, sizeof(*address));
    int err = errno;
    int ok = -1;
    if (result < 0 && err == EADDRINUSE) {
        errno = err;
        perror("bind (second socket)");
        puts("EADDRINUSE: occupied address/port detected.");
        ok = 0;
    } else if (result < 0) {
        errno = err;
        perror("bind (second socket)");
    } else {
        fprintf(stderr, "Unexpected: second bind succeeded\n");
    }
    if (close_socket(other) < 0) return -1;
    return ok;
}

int main(int argc, char **argv) {
    int demo = argc == 2 && strcmp(argv[1], "--freebind") == 0;
    if (argc != 1 && !demo) {
        fprintf(stderr, "Usage: %s [--freebind]\n", argv[0]);
        return EXIT_FAILURE;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("Lab 1 | Intermediate | Variant 7 | TCP IPv4\n");
    if (demo) puts("Demo: IP_FREEBIND enabled (nonlocal bind allowed on Linux).");

    /* 1. Create TCP socket and fill IPv4 address. */
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return EXIT_FAILURE; }
    printf("socket(): fd = %d\n", fd);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    int converted = inet_pton(AF_INET, IP, &addr.sin_addr);
    if (converted != 1) {
        if (converted == 0) fprintf(stderr, "Invalid IPv4 address: %s\n", IP);
        else perror("inet_pton");
        close_socket(fd); return EXIT_FAILURE;
    }
    char ip_text[INET_ADDRSTRLEN];
    if (!inet_ntop(AF_INET, &addr.sin_addr, ip_text, sizeof(ip_text))) {
        perror("inet_ntop"); close_socket(fd); return EXIT_FAILURE;
    }
    const unsigned char *bytes = (const unsigned char *)&addr.sin_port;
    printf("Address: %s:%u\n", ip_text, (unsigned)ntohs(addr.sin_port));
    printf("Network-order port bytes: %02X %02X\n", bytes[0], bytes[1]);

    /* 2. Bind to the exact address and port from variant 7. */
    if (configure_demo(fd, demo) < 0) { close_socket(fd); return EXIT_FAILURE; }
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        int err = errno;
        perror("bind");
        if (err == EADDRINUSE) fprintf(stderr, "EADDRINUSE: port is occupied.\n");
        if (err == EADDRNOTAVAIL) fprintf(stderr, "EADDRNOTAVAIL: assign %s locally first, or use the Linux --freebind demonstration.\n", IP);
        close_socket(fd); return EXIT_FAILURE;
    }
    printf("bind(): success, %s:%u\n", ip_text, (unsigned)ntohs(addr.sin_port));
    int ok = check_conflict(&addr, demo);

    /* 3. Observe actual descriptors, close the socket, then observe again. */
    if (show_fds("--- Before close(): /proc/self/fd ---") < 0) ok = -1;
    if (close_socket(fd) < 0) return EXIT_FAILURE;
    printf("close(%d): success\n", fd);
    if (show_fds("--- After close(): /proc/self/fd ---") < 0) ok = -1;
    errno = 0;
    if (fcntl(fd, F_GETFD) == -1 && errno == EBADF) {
        printf("FD %d released: EBADF confirmed.\n", fd);
    } else {
        fprintf(stderr, "Could not confirm descriptor release.\n"); ok = -1;
    }
    return ok == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
