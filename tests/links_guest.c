/* Copyright (c) 2026 hors<horsicq@gmail.com> */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utime.h>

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

static int put(const char *name, const char *text)
{
    const int fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0644), n = (int)strlen(text);
    return fd < 0 || write(fd, text, n) != n || close(fd);
}

static int holds(const char *name, const char *text)
{
    char buf[16];
    const int fd = open(name, O_RDONLY), n = fd < 0 ? -1 : (int)read(fd, buf, sizeof(buf));
    if (fd >= 0) close(fd);
    return n == (int)strlen(text) && !memcmp(buf, text, n);
}

/* ".." after a link leaves the folder that the link names. */
static int paths(void)
{
    struct stat s;
    char buf[16];
    int dir;
    CHECK(!mkdir("d", 0755) && !mkdir("d/sub", 0700) && !stat("d/sub", &s) && (s.st_mode & 0777) == 0700);
    CHECK(!symlink("d/sub", "ds") && !put("d/x", "right") && !put("x", "wrong"));
    CHECK(holds("ds/../x", "right") && !put("ds/../x", "new") && holds("d/x", "new") && holds("x", "wrong"));
    CHECK(holds("./ds/./..//x", "new") && !stat("ds/../x", &s) && s.st_size == 3);
    dir = open(".", O_RDONLY | O_DIRECTORY);
    CHECK(dir >= 0 && !fstatat(dir, "ds/../x", &s, 0) && s.st_size == 3 && !close(dir));
    CHECK(!symlink("../x", "d/sub/up") && holds("ds/up", "new"));
    CHECK(!rename("ds/../x", "ds/../y") && holds("d/y", "new") && !unlink("ds/../y") && access("d/y", F_OK) == -1);

    CHECK(!lstat("ds", &s) && S_ISLNK(s.st_mode) && !lstat("ds/", &s) && S_ISDIR(s.st_mode));
    CHECK(readlink("ds", buf, sizeof(buf)) == 5 && readlink("ds/", buf, sizeof(buf)) == -1 && errno == EINVAL);
    CHECK(unlink("ds/") == -1 && errno == ENOTDIR && rmdir("ds/") == -1 && errno == ENOTDIR);
    CHECK(mkdir("ds/", 0755) == -1 && errno == EEXIST && !stat("d/sub", &s));
    CHECK(!symlink("x", "file") && open("file/", O_RDONLY) == -1);
    CHECK(!symlink("loop", "loop") && open("loop/x", O_RDONLY) == -1 && errno == ELOOP);
    CHECK(!unlink("loop") && !unlink("file") && !unlink("ds/up") && !unlink("ds") && !unlink("x") && !rmdir("d/sub") && !rmdir("d"));
    return 0;
}

static int run(const char *path)
{
    int status;
    const pid_t pid = fork();
    if (!pid) {
        execl(path, path, "child", (char *)0);
        _exit(errno);
    }
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* Times and programs through a symbolic and a hard link. */
static int targets(void)
{
    static char block[65536];
    struct utimbuf when = {1000000, 1000000};
    struct timespec times[2] = {{3000000, 0}, {3000000, 0}};
    struct stat s;
    int in, out, n;
    CHECK(!put("f", "1") && !symlink("f", "g") && !link("f", "h"));
    CHECK(!utime("g", &when) && !stat("f", &s) && s.st_mtime == 1000000);
    when.modtime = 2000000;
    CHECK(!utime("h", &when) && !stat("f", &s) && s.st_mtime == 2000000);
    CHECK(!utimensat(AT_FDCWD, "g", times, AT_SYMLINK_NOFOLLOW) && !stat("f", &s) && s.st_mtime == 2000000);
    CHECK(!unlink("g") && !unlink("h") && !unlink("f"));

    in = open("/proc/self/exe", O_RDONLY);
    out = open("prog", O_WRONLY | O_CREAT | O_TRUNC, 0755);
    CHECK(in >= 0 && out >= 0);
    while ((n = (int)read(in, block, sizeof(block))) > 0) CHECK(write(out, block, n) == n);
    CHECK(!close(in) && !close(out) && !chmod("prog", 0755) && !symlink("prog", "soft") && !link("prog", "hard"));
    CHECK(run("./prog") == 77 && run("./soft") == 77 && run("./hard") == 77 && run("./none") == ENOENT);
    CHECK(!put("script", "#!./soft\n") && !chmod("script", 0755) && run("./script") == 77);
    CHECK(!unlink("script") && !unlink("soft") && !unlink("hard") && !unlink("prog"));
    return 0;
}

static int descriptors(void)
{
    struct pollfd wait = {-1, POLLIN, 0};
    struct stat s;
    char c = 0;
    int ends[2], fd, status;
    pid_t pid;
    CHECK(!pipe(ends) && !fchmod(ends[0], 0600) && !fstat(ends[0], &s) && S_ISFIFO(s.st_mode) && (s.st_mode & 0777) == 0600);
    CHECK(!close(ends[0]) && !close(ends[1]) && !fchmod(1, 0600));
    fd = memfd_create("m", 0);
    CHECK(fd >= 0 && !fchmod(fd, 0640) && !fstat(fd, &s) && (s.st_mode & 0777) == 0640 && !close(fd));

    /* No hang-up before the first writer, and one after the last. */
    CHECK(!mkfifo("q", 0600) && truncate("q", 0) == -1 && errno == EINVAL);
    wait.fd = open("q", O_RDONLY | O_NONBLOCK);
    CHECK(wait.fd >= 0 && poll(&wait, 1, 0) == 0 && read(wait.fd, &c, 1) == 0);
    pid = fork();
    CHECK(pid >= 0);
    if (!pid) {
        usleep(50000);
        fd = open("q", O_WRONLY);
        _exit(fd < 0 || write(fd, "z", 1) != 1);
    }
    CHECK(poll(&wait, 1, 5000) == 1 && (wait.revents & POLLIN) && read(wait.fd, &c, 1) == 1 && c == 'z');
    CHECK(waitpid(pid, &status, 0) == pid && !status);
    CHECK(poll(&wait, 1, 0) == 1 && (wait.revents & POLLHUP) && read(wait.fd, &c, 1) == 0);
    CHECK(!close(wait.fd) && !unlink("q"));
    return 0;
}

int main(int argc, char **argv)
{
    int first, second;
    char value = 0;
    if (argc > 1 && (!strcmp(argv[1], "child") || !strcmp(argv[1], "./script"))) return 77;
    CHECK(!paths() && !targets() && !descriptors());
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
