/* Cross-compiled by the Linux front-end tests and run inside the guest. */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

static int read_maps(uintptr_t code, uintptr_t stack, uintptr_t heap)
{
    FILE *maps = fopen("/proc/self/maps", "r");
    char line[2048], perms[5];
    unsigned long long first, last, previous = 0;
    int seen = 0;
    if (!maps) return 1;
    while (fgets(line, sizeof(line), maps)) {
        if (sscanf(line, "%llx-%llx %4s", &first, &last, perms) != 3 ||
            first < previous || last <= first || strlen(perms) != 4) return 2;
        if (first <= code && code < last && perms[2] == 'x') seen |= 1;
        if (first <= stack && stack < last && perms[1] == 'w' && strstr(line, "[stack]")) seen |= 2;
        if (first <= heap && heap < last && perms[1] == 'w') seen |= 4;
        if (strstr(line, "[heap]")) seen |= 8;
        previous = last;
    }
    fclose(maps);
    return seen == 15 ? 0 : 10 + seen;
}

int main(void)
{
    int local;
    char data[2048], prefix[8];
    struct stat status;
    void *block = malloc(100);
    if (!block || syscall(SYS_brk, 0) <= 0) return 3;
    int result = read_maps((uintptr_t)main, (uintptr_t)&local, (uintptr_t)block);
    free(block);
    if (result) return result;
    FILE *file = fopen("/proc/self/stat", "r");
    if (!file || !fgets(data, sizeof(data), file) || atoi(data) != getpid() ||
        !strstr(data, ") R ") || !strchr(data, '(')) return 4;
    fclose(file);
    int fd = open("/proc/cpuinfo", O_RDONLY);
    if (fd < 0 || fstat(fd, &status) || !S_ISREG(status.st_mode) ||
        read(fd, prefix, sizeof(prefix)) != sizeof(prefix) || lseek(fd, 0, SEEK_SET) != 0) return 5;
    ssize_t n = read(fd, data, sizeof(data) - 1);
    if (n <= (ssize_t)sizeof(prefix) || memcmp(data, prefix, sizeof(prefix))) return 6;
    data[n] = 0;
    if (!strstr(data, "processor") || !strstr(data, "model name")) return 7;
    close(fd);
    if (stat("/proc/self/maps", &status) || !S_ISREG(status.st_mode) ||
        open("/proc/self/stat", O_WRONLY) != -1) return 8;
    return 0;
}
