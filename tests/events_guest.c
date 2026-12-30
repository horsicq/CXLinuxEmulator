/* Copyright (c) 2026 hors<horsicq@gmail.com> */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/timerfd.h>
#include <termios.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { printf("Failed %d: %s (errno %d)\n", __LINE__, #test, errno); return 1; } } while (0)

static int counters(void)
{
    const int fd = eventfd(3, EFD_NONBLOCK | EFD_CLOEXEC);
    eventfd_t n;
    CHECK(fd >= 0 && (fcntl(fd, F_GETFD) & FD_CLOEXEC));
    CHECK(eventfd_read(fd, &n) == 0 && n == 3);
    CHECK(eventfd_read(fd, &n) < 0 && errno == EAGAIN);
    CHECK(eventfd_write(fd, UINT64_MAX) < 0 && errno == EINVAL);
    CHECK(eventfd_write(fd, UINT64_MAX - 1) == 0);
    CHECK(eventfd_write(fd, 1) < 0 && errno == EAGAIN);
    CHECK(eventfd_read(fd, &n) == 0 && n == UINT64_MAX - 1);
    CHECK(eventfd_write(fd, 42) == 0);
    const int other = dup(fd);
    CHECK(other >= 0 && close(fd) == 0);
    CHECK(eventfd_read(other, &n) == 0 && n == 42);
    CHECK(close(other) == 0);
    const int sem = eventfd(2, EFD_SEMAPHORE);
    CHECK(sem >= 0);
    CHECK(eventfd_read(sem, &n) == 0 && n == 1);
    CHECK(eventfd_read(sem, &n) == 0 && n == 1);
    CHECK(close(sem) == 0);
    return 0;
}

static int timers(void)
{
    const int timer = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK);
    struct itimerspec arm = {{0, 10000000}, {0, 10000000}}, old, now, off = {0};
    struct pollfd p = {timer, POLLIN, 0};
    uint64_t n;
    CHECK(timer >= 0);
    CHECK(read(timer, &n, 8) < 0 && errno == EAGAIN);
    CHECK(timerfd_settime(timer, 0, &arm, &old) == 0 && old.it_value.tv_sec == 0 && old.it_value.tv_nsec == 0);
    CHECK(timerfd_gettime(timer, &now) == 0 && now.it_interval.tv_nsec == 10000000);
    CHECK(poll(&p, 1, 100) == 1 && (p.revents & POLLIN));
    CHECK(read(timer, &n, 8) == 8 && n >= 1);
    CHECK(timerfd_settime(timer, 0, &off, &old) == 0 && old.it_interval.tv_nsec == 10000000);
    CHECK(poll(&p, 1, 1) == 0);
    CHECK(fcntl(timer, F_SETFL, 0) == 0);
    arm.it_interval.tv_nsec = 0;
    CHECK(timerfd_settime(timer, 0, &arm, NULL) == 0);
    CHECK(read(timer, &n, 8) == 8 && n == 1);
    arm.it_value.tv_sec = -1;
    CHECK(timerfd_settime(timer, 0, &arm, NULL) < 0 && errno == EINVAL);
    CHECK(close(timer) == 0);
    return 0;
}

static int events(void)
{
    const int ep = epoll_create1(EPOLL_CLOEXEC);
    const int timer = timerfd_create(CLOCK_MONOTONIC, 0);
    struct itimerspec arm = {{0, 0}, {0, 20000000}};
    int fds[2];
    struct epoll_event event = {.events = EPOLLIN | EPOLLET, .data.u64 = UINT64_C(0x1020304050607080)}, out[2];
    uint64_t ticks;
    char c;
    CHECK(ep >= 0 && (fcntl(ep, F_GETFD) & FD_CLOEXEC));
    CHECK(pipe(fds) == 0 && timer >= 0);
    CHECK(epoll_ctl(ep, EPOLL_CTL_ADD, fds[0], &event) == 0);
    CHECK(epoll_ctl(ep, EPOLL_CTL_ADD, fds[0], &event) < 0 && errno == EEXIST);
    CHECK(epoll_wait(ep, out, 2, 0) == 0);
    CHECK(write(fds[1], "x", 1) == 1);
    CHECK(epoll_wait(ep, out, 2, 100) == 1 && out[0].data.u64 == event.data.u64 && out[0].events == EPOLLIN);
    CHECK(epoll_wait(ep, out, 2, 0) == 0);
    CHECK(read(fds[0], &c, 1) == 1 && c == 'x');
    CHECK(write(fds[1], "y", 1) == 1);
    CHECK(epoll_wait(ep, out, 2, 0) == 1);
    event.events = EPOLLIN | EPOLLONESHOT;
    event.data.u64 = 22;
    CHECK(epoll_ctl(ep, EPOLL_CTL_MOD, fds[0], &event) == 0);
    CHECK(epoll_wait(ep, out, 2, 0) == 1 && out[0].data.u64 == 22);
    CHECK(epoll_wait(ep, out, 2, 0) == 0);
    CHECK(epoll_ctl(ep, EPOLL_CTL_DEL, fds[0], NULL) == 0);
    event.events = EPOLLIN;
    event.data.u64 = UINT64_C(0x8877665544332211);
    CHECK(epoll_ctl(ep, EPOLL_CTL_ADD, timer, &event) == 0);
    CHECK(timerfd_settime(timer, 0, &arm, NULL) == 0);
    CHECK(epoll_wait(ep, out, 2, 100) == 1 && out[0].data.u64 == event.data.u64);
    CHECK(read(timer, &ticks, sizeof(ticks)) == sizeof(ticks) && ticks == 1);
    CHECK(epoll_wait(ep, out, 2, 1) == 0);
    CHECK(!close(fds[0]) && !close(fds[1]) && !close(ep) && !close(timer));
    return 0;
}

static int signals(void)
{
    sigset_t set, old;
    struct signalfd_siginfo info;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR1);
    CHECK(sigprocmask(SIG_BLOCK, &set, &old) == 0);
    int fd = signalfd(-1, &set, SFD_NONBLOCK);
    struct pollfd p = {fd, POLLIN, 0};
    CHECK(fd >= 0 && raise(SIGUSR1) == 0);
    CHECK(poll(&p, 1, 0) == 1 && p.revents == POLLIN);
    CHECK(read(fd, &info, sizeof(info)) == sizeof(info) && info.ssi_signo == SIGUSR1 && info.ssi_pid == (uint32_t)getpid());
    CHECK(read(fd, &info, sizeof(info)) < 0 && errno == EAGAIN);
    CHECK(signalfd(fd, &set, 0) == fd && kill(getpid(), SIGUSR1) == 0);
    CHECK(read(fd, &info, sizeof(info)) == sizeof(info) && info.ssi_signo == SIGUSR1);
    CHECK(sigprocmask(SIG_SETMASK, &old, NULL) == 0 && close(fd) == 0);
    return 0;
}

static int files(void)
{
    int fd = inotify_init1(IN_NONBLOCK);
    const char *name = "events.tmp";
    char buffer[1024] __attribute__((aligned(8)));
    CHECK(fd >= 0);
    int wd = inotify_add_watch(fd, ".", IN_CREATE | IN_MODIFY | IN_CLOSE_WRITE | IN_DELETE);
    CHECK(wd > 0);
    int out = open(name, O_CREAT | O_WRONLY | O_EXCL, 0600);
    CHECK(out >= 0 && write(out, "data", 4) == 4 && close(out) == 0 && unlink(name) == 0);
    int pending = 0;
    CHECK(ioctl(fd, FIONREAD, &pending) == 0 && pending > 0);
    CHECK(read(fd, buffer, 12) < 0 && errno == EINVAL);
    ssize_t n = read(fd, buffer, sizeof(buffer));
    CHECK(n == pending);
    unsigned mask = 0;
    for (ssize_t at = 0; at < n;) {
        const struct inotify_event *ev = (void *)(buffer + at);
        CHECK(ev->wd == wd && ev->len && !strcmp(ev->name, name));
        mask |= ev->mask;
        at += sizeof(*ev) + ev->len;
    }
    CHECK(mask == (IN_CREATE | IN_MODIFY | IN_CLOSE_WRITE | IN_DELETE));
    CHECK(inotify_rm_watch(fd, wd) == 0);
    CHECK(read(fd, buffer, sizeof(buffer)) > 0 && (((struct inotify_event *)(void *)buffer)->mask & IN_IGNORED));
    CHECK(close(fd) == 0);
    return 0;
}

static int pairs(void)
{
    int s[2];
    char data[8] = {0};
    CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, s) == 0);
    CHECK(read(s[0], data, 3) < 0 && errno == EAGAIN);
    CHECK(write(s[0], "abc", 3) == 3 && read(s[1], data, 8) == 3 && !memcmp(data, "abc", 3));
    CHECK(send(s[1], "xy", 2, 0) == 2 && recv(s[0], data, 8, 0) == 2 && !memcmp(data, "xy", 2));
    CHECK(shutdown(s[0], SHUT_WR) == 0 && read(s[1], data, 8) == 0);
    CHECK(write(s[1], "z", 1) == 1 && read(s[0], data, 8) == 1 && data[0] == 'z');
    CHECK(close(s[0]) == 0 && read(s[1], data, 8) == 0 && close(s[1]) == 0);
    CHECK(socketpair(AF_UNIX, SOCK_DGRAM, 0, s) == 0);
    CHECK(write(s[0], "abc", 3) == 3 && write(s[0], "def", 3) == 3);
    CHECK(recv(s[1], data, 1, MSG_PEEK) == 1 && data[0] == 'a');
    CHECK(recv(s[1], data, 1, MSG_TRUNC) == 3);
    CHECK(read(s[1], data, 8) == 3 && !memcmp(data, "def", 3));
    CHECK(!close(s[0]) && !close(s[1]));
    return 0;
}

static int terminals(void)
{
    int m = posix_openpt(O_RDWR | O_NOCTTY);
    CHECK(m >= 0 && grantpt(m) == 0 && unlockpt(m) == 0);
    char *name = ptsname(m);
    CHECK(name && !strncmp(name, "/dev/pts/", 9));
    int s = open(name, O_RDWR | O_NOCTTY);
    struct termios t;
    CHECK(s >= 0 && isatty(s) && isatty(m) && !tcgetattr(s, &t));
    struct stat st;
    CHECK(!fstat(s, &st) && S_ISCHR(st.st_mode));
    cfmakeraw(&t);
    CHECK(!tcsetattr(s, TCSANOW, &t));
    struct winsize winsize = {.ws_row = 32, .ws_col = 120}, got;
    CHECK(!ioctl(m, TIOCSWINSZ, &winsize) && !ioctl(s, TIOCGWINSZ, &got) && got.ws_col == 120);
    char data[8] = {0};
    CHECK(write(s, "abc", 3) == 3 && read(m, data, 8) == 3 && !memcmp(data, "abc", 3));
    CHECK(write(m, "xy", 2) == 2 && read(s, data, 8) == 2 && !memcmp(data, "xy", 2));
    CHECK(close(m) == 0 && close(s) == 0);
    return 0;
}

static int processor(void)
{
    unsigned cpu = -1, node = -1;
    CHECK(syscall(SYS_getcpu, &cpu, &node, NULL) == 0 && !cpu && !node);
    return 0;
}

int main(void)
{
    return counters() || timers() || events() || signals() || files() || pairs() || terminals() || processor();
}
