#include "utils.h"

#include <time.h>

double getCurrentTimeMs(void) {
    struct timespec ts;

    /*
     * ISO C11 timespec_get(..., TIME_UTC) provides sub-millisecond wall-clock
     * resolution portably across C11 toolchains, though it is not monotonic.
     */
    if (timespec_get(&ts, TIME_UTC) == TIME_UTC) {
        return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
    }

    return ((double)clock() / (double)CLOCKS_PER_SEC) * 1000.0;
}

double getElapsedTimeMs(double startMs, double endMs) {
    if (endMs < startMs) {
        return 0.0;
    }
    return endMs - startMs;
}

int clampInt(int value, int minVal, int maxVal) {
    if (value < minVal) {
        return minVal;
    }
    if (value > maxVal) {
        return maxVal;
    }
    return value;
}

int maxInt(int a, int b) {
    return (a > b) ? a : b;
}

int minInt(int a, int b) {
    return (a < b) ? a : b;
}
