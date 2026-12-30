/* Copyright (c) 2026 hors<horsicq@gmail.com> */
/* read_only.cmake prepares the files and checks them again on the host. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { printf("Failed %d: %s (errno %d)\n", __LINE__, #test, errno); return 1; } } while (0)

static int denied(const char *name, int flags)
{
    errno = 0;
    return open(name, flags, 0644) == -1 && errno == EACCES;
}

static int kept(const char *name)
{
    struct stat s;
    char text[16];
    int fd;
    CHECK(!stat(name, &s) && S_ISREG(s.st_mode) && (s.st_mode & 0222) == 0 && s.st_size == 8);
    CHECK(denied(name, O_WRONLY) && denied(name, O_RDWR) && denied(name, O_WRONLY | O_APPEND));
    CHECK(denied(name, O_WRONLY | O_TRUNC) && denied(name, O_RDWR | O_CREAT | O_TRUNC));
    CHECK(open(name, O_WRONLY | O_CREAT | O_EXCL, 0644) == -1 && errno == EEXIST);
    CHECK(truncate(name, 0) == -1 && errno == EACCES);
    CHECK(!access(name, F_OK) && !access(name, R_OK) && access(name, W_OK) == -1 && errno == EACCES);
    CHECK(faccessat(AT_FDCWD, name, R_OK | W_OK, 0) == -1 && errno == EACCES);
    fd = open(name, O_RDONLY);
    CHECK(fd >= 0 && !fstat(fd, &s) && (s.st_mode & 0222) == 0);
    CHECK(read(fd, text, sizeof(text)) == 8 && !memcmp(text, "ORIGINAL", 8));
    CHECK(write(fd, "x", 1) == -1 && ftruncate(fd, 0) == -1 && !close(fd));
    return 0;
}

int main(void)
{
    struct stat s;
    int fd;
    CHECK(!kept("locked.txt"));
    CHECK(!symlink("locked.txt", "soft") && !kept("soft") && !unlink("soft"));
    CHECK(!link("locked.txt", "hard") && !kept("hard") && !unlink("hard"));
    CHECK(!kept("locked.txt"));

    /* Neither the attribute of another file nor of the folder matters. */
    CHECK(!stat("free.txt", &s) && (s.st_mode & 0200) && !access("free.txt", W_OK));
    fd = open("free.txt", O_WRONLY | O_TRUNC);
    CHECK(fd >= 0 && write(fd, "CHANGED", 7) == 7 && !close(fd));
    fd = open("new.txt", O_WRONLY | O_CREAT, 0644);
    CHECK(fd >= 0 && write(fd, "NEW", 3) == 3 && !close(fd));

    /* The owner may give the permission back. */
    CHECK(denied("given.txt", O_WRONLY) && !chmod("given.txt", 0444) && denied("given.txt", O_WRONLY));
    CHECK(!chmod("given.txt", 0644) && !stat("given.txt", &s) && (s.st_mode & 0777) == 0644 && !access("given.txt", W_OK));
    fd = open("given.txt", O_WRONLY | O_TRUNC);
    CHECK(fd >= 0 && write(fd, "CHANGED", 7) == 7 && !close(fd));
    puts("read-only host files passed");
    return 0;
}
