#define _GNU_SOURCE
#include <dlfcn.h>
#include <sys/time.h>
#include <time.h>

static double g_fake_seconds = 0.0;
static int g_use_fake = 0;

void fakeclock_enable(int on) { g_use_fake = on; }
void fakeclock_set(double seconds) { g_fake_seconds = seconds; }

int gettimeofday(struct timeval *tv, void *tz) {
    if (g_use_fake && tv) {
        tv->tv_sec = (time_t)g_fake_seconds;
        tv->tv_usec = (suseconds_t)((g_fake_seconds - (double)tv->tv_sec) * 1e6);
        return 0;
    }
    static int (*real_gettimeofday)(struct timeval *, void *) = NULL;
    if (!real_gettimeofday) real_gettimeofday = dlsym(RTLD_NEXT, "gettimeofday");
    return real_gettimeofday(tv, tz);
}

int clock_gettime(clockid_t clk, struct timespec *tp) {
    if (g_use_fake && tp && (clk == CLOCK_REALTIME || clk == CLOCK_MONOTONIC || clk == CLOCK_MONOTONIC_RAW)) {
        tp->tv_sec = (time_t)g_fake_seconds;
        tp->tv_nsec = (long)((g_fake_seconds - (double)tp->tv_sec) * 1e9);
        return 0;
    }
    static int (*real_clock_gettime)(clockid_t, struct timespec *) = NULL;
    if (!real_clock_gettime) real_clock_gettime = dlsym(RTLD_NEXT, "clock_gettime");
    return real_clock_gettime(clk, tp);
}
