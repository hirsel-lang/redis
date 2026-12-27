// Gives a server its wall clock from a shared file of one little-endian i64 of Unix ms.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
static volatile int64_t *cell;
static int (*real_clock)(clockid_t, struct timespec *);
__attribute__((constructor)) static void start(void) {
    int fd = open(getenv("CLOCK_FILE"), O_RDONLY);
    cell = mmap(0, 8, PROT_READ, MAP_SHARED, fd, 0);
    if (fd < 0 || cell == MAP_FAILED) _exit(9);
}
int gettimeofday(struct timeval *restrict t, void *restrict z) {
    int64_t ms = *cell;
    t->tv_sec = ms / 1000;
    t->tv_usec = ms % 1000 * 1000;
    return 0;
}
time_t time(time_t *t) {
    time_t s = *cell / 1000;
    if (t) *t = s;
    return s;
}
int clock_gettime(clockid_t id, struct timespec *t) {
    if (id == CLOCK_REALTIME || id == CLOCK_REALTIME_COARSE) {
        int64_t ms = *cell;
        t->tv_sec = ms / 1000;
        t->tv_nsec = ms % 1000 * 1000000;
        return 0;
    }
    if (!real_clock) real_clock = dlsym(RTLD_NEXT, "clock_gettime");
    return real_clock(id, t);
}
// With a TSC clock the server reuses a wall time for a millisecond, so it must not find one.
// Its build turns fopen into fopen64.
FILE *fopen64(const char *path, const char *mode) {
    static FILE *(*real)(const char *, const char *);
    if (!real) real = dlsym(RTLD_NEXT, "fopen64");
    return strstr(path, "current_clocksource") ? NULL : real(path, mode);
}
