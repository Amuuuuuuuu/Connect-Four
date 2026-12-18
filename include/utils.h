#ifndef UTILS_H
#define UTILS_H

double getCurrentTimeMs(void);
double getElapsedTimeMs(double startMs, double endMs);
int clampInt(int value, int minVal, int maxVal);
int maxInt(int a, int b);
int minInt(int a, int b);

#endif /* UTILS_H */
