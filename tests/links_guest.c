/* Copyright (c) 2026 hors<horsicq@gmail.com> */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { printf("Failed %d: %s (errno %d)\n", __LINE__, #test, errno); return 1; } } while (0)

static int links(void)
{
    struct stat s, alias;
    char buf[10];
    int fd, dir;

    CHECK(!mkdir("d", 0755));
    dir = open("d", O_DIRECTORY | O_RDONLY);
    CHECK(dir >= 0);
    fd = openat(dir, "a", O_CREAT | O_WRONLY, 0644);
    CHECK(fd >= 0 && write(fd, "abc", 3) == 3 && !close(fd));
    CHECK(!chmod("d/a", 0600) && !stat("d/a", &s) && (s.st_mode & 0777) == 0600);
    CHECK(!symlinkat("a", dir, "s"));
    CHECK(!lstat("d/s", &alias) && S_ISLNK(alias.st_mode) && alias.st_size == 1);
    CHECK(readlinkat(dir, "s", buf, sizeof(buf)) == 1 && buf[0] == 'a');
    CHECK(open("d/s", O_NOFOLLOW | O_RDONLY) == -1 && errno == ELOOP);
    CHECK(!linkat(dir, "s", dir, "b", AT_SYMLINK_FOLLOW));
    CHECK(link("d/a", "d/b") == -1 && errno == EEXIST);
    fd = open("d/s", O_RDONLY);
    CHECK(fd >= 0 && read(fd, buf, 3) == 3 && !memcmp(buf, "abc", 3));
    CHECK(!fchmod(fd, 0640) && !fstat(fd, &s) && s.st_nlink == 2);
    CHECK(!fstatat(dir, "b", &alias, 0) && s.st_ino == alias.st_ino && (alias.st_mode & 0777) == 0640);
    CHECK(!close(fd) && !unlink("d/a"));
    CHECK(stat("d/s", &alias) == -1 && errno == ENOENT);
    CHECK(!unlink("d/s") && !rename("d/b", "d/c"));
    CHECK(!stat("d/c", &alias) && alias.st_nlink == 1 && (alias.st_mode & 0777) == 0640);
    CHECK(!unlinkat(dir, "c", 0) && !close(dir) && !rmdir("d"));
    return 0;
}

static int fifo(int child_writes)
{
    struct stat s;
    char c = 0;
    int fd, status;
    pid_t pid;
    CHECK(!mkfifo("q", 0600) && !stat("q", &s) && S_ISFIFO(s.st_mode));
    CHECK(mkfifo("q", 0600) == -1 && errno == EEXIST);
    CHECK(open("q", O_WRONLY | O_NONBLOCK) == -1 && errno == ENXIO);
    pid = fork();
    CHECK(pid >= 0);
    if ((pid == 0) == child_writes) {
        fd = open("q", O_WRONLY);
        CHECK(fd >= 0 && write(fd, "x", 1) == 1 && !close(fd));
    } else {
        fd = open("q", O_RDONLY);
        CHECK(fd >= 0 && read(fd, &c, 1) == 1 && c == 'x');
        CHECK(read(fd, &c, 1) == 0 && !close(fd));
    }
    if (!pid) _exit(0);
    CHECK(waitpid(pid, &status, 0) == pid && status == 0);
    CHECK(!unlink("q"));
    return 0;
}

int main(void)
{
    int first, second;
    char value = 0;
    CHECK(!links() && !fifo(1) && !fifo(0));
    CHECK(!mkfifo("q", 0600));
    first = open("q", O_RDWR | O_NONBLOCK);
    CHECK(first >= 0 && write(first, "a", 1) == 1 && !unlink("q"));
    CHECK(!mkfifo("q", 0600));
    second = open("q", O_RDWR | O_NONBLOCK);
    CHECK(second >= 0 && read(second, &value, 1) == -1 && errno == EAGAIN);
    CHECK(read(first, &value, 1) == 1 && value == 'a');
    CHECK(!close(first) && !close(second) && !unlink("q"));
    puts("guest file links, modes and FIFO passed");
    return 0;
}
