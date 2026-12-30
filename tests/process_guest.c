/* Copyright (c) 2026 hors<horsicq@gmail.com> */
#define _GNU_SOURCE
#include <errno.h>
#include <fenv.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/wait.h>
#include <ucontext.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { printf("Failed %d: %s (errno %d)\n", __LINE__, #test, errno); return 1; } } while (0)

static volatile sig_atomic_t delivered, on_stack, context_valid;
static char alternate[16384];
static _Thread_local volatile int local = 7;

static void handler(int sig)
{
    delivered = sig;
}

static void with_info(int sig, siginfo_t *info, void *context)
{
    const uintptr_t sp = (uintptr_t)&sig;
    ucontext_t *uc = context;
    on_stack = sp >= (uintptr_t)alternate && sp < (uintptr_t)alternate + sizeof(alternate);
    if (info->si_signo == sig) delivered = sig;
#if defined(__powerpc64__)
    context_valid = uc->uc_mcontext.gp_regs[32] && uc->uc_mcontext.gp_regs[1];
#elif defined(__powerpc__)
    context_valid = uc->uc_regs && uc->uc_regs->gregs[32] && uc->uc_regs->gregs[1];
#elif defined(__riscv)
    context_valid = uc->uc_mcontext.__gregs[REG_PC] && uc->uc_mcontext.__gregs[REG_SP];
#elif defined(__mips__)
    context_valid = uc->uc_mcontext.pc && uc->uc_mcontext.gregs[29];
#else
    context_valid = uc != NULL;
#endif
    fesetround(FE_DOWNWARD);
}

/* Exercise return from a handler on a separately mapped thread stack. */
static void *signal_worker(void *arg)
{
    if (raise(SIGUSR1) || delivered != SIGUSR1) return NULL;
    return arg;
}

static void *worker(void *arg)
{
    if (local != 7 || fegetround() != FE_UPWARD) return NULL;
    local = 9;
    if (fesetround(FE_DOWNWARD)) return NULL;
    *(int *)arg += local;
    return arg;
}

int main(void)
{
#if defined(__powerpc__)
    __asm__ volatile ("isync" : : : "memory");
#endif
    CHECK(signal(SIGUSR1, handler) != SIG_ERR);
    CHECK(raise(SIGUSR1) == 0 && delivered == SIGUSR1);
    CHECK(fesetround(FE_UPWARD) == 0);
    stack_t stack = {.ss_sp = alternate, .ss_size = sizeof(alternate)};
    CHECK(sigaltstack(&stack, NULL) == 0);
    struct sigaction action = {.sa_flags = SA_SIGINFO | SA_ONSTACK, .sa_sigaction = with_info};
    sigemptyset(&action.sa_mask);
    CHECK(sigaction(SIGUSR2, &action, NULL) == 0);
    sigset_t set, pending;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR2);
#if defined(__mips__)
    CHECK(sigaddset(&set, 81) == 0); /* upper half of the 128-bit mask */
#endif
    CHECK(sigprocmask(SIG_BLOCK, &set, NULL) == 0);
#if defined(__mips__)
    CHECK(sigprocmask(SIG_SETMASK, NULL, &pending) == 0 && sigismember(&pending, 81) == 1);
#endif
    CHECK(raise(SIGUSR2) == 0 && delivered == SIGUSR1);
    CHECK(sigpending(&pending) == 0 && sigismember(&pending, SIGUSR2) == 1);
    CHECK(sigprocmask(SIG_UNBLOCK, &set, NULL) == 0);
    CHECK(delivered == SIGUSR2 && context_valid && on_stack);
    CHECK(fegetround() == FE_UPWARD);

    pthread_t workers[3];
    int values[] = {1, 2, 3};
    void *signal_result = NULL;
    CHECK(pthread_create(&workers[0], NULL, signal_worker, values) == 0);
    CHECK(pthread_join(workers[0], &signal_result) == 0 && signal_result == values);
    for (unsigned i = 0; i < 3; ++i) CHECK(pthread_create(&workers[i], NULL, worker, &values[i]) == 0);
    for (unsigned i = 0; i < 3; ++i) {
        void *result = NULL;
        CHECK(pthread_join(workers[i], &result) == 0);
        CHECK(result == &values[i] && values[i] == 10 + (int)i);
    }
    CHECK(fegetround() == FE_UPWARD && local == 7);

    const pid_t parent = getpid();
    const pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        if (getppid() != parent || getpid() == parent) _exit(1);
        local = 9;
        _exit(local);
    }
    int status;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 9 && local == 7);
    puts("ok");
    return 0;
}
