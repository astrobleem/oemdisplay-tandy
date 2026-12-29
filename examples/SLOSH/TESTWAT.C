/* Checks the water on a development computer:  gcc -o testwat TESTWAT.C && ./testwat */
#include <stdio.h>
#include <string.h>
#include "WATER.H"

static long checks;
static int failures;

static void check(int ok, const char *what)
{
    checks++;
    if (!ok && failures++ < 10) printf("FAIL %s\n", what);
}

/* Runs until the water is still. Returns the ticks it took and the highest wave. */
static int settle(int *top)
{
    int t, i, moving = 1;

    for (t = 0; t < 2000 && moving; t++) {
        step(0);
        moving = 0;
        for (i = 0; i < SAMPLES; i++) {
            check(height[i] >= -HMAX && height[i] <= HMAX, "height out of range");
            check(velocity[i] >= -VMAX && velocity[i] <= VMAX, "speed out of range");
            if (height[i] || velocity[i]) moving = 1;
            if (height[i] > *top) *top = height[i];
            if (-height[i] > *top) *top = -height[i];
        }
    }
    return t;
}

int main(void)
{
    unsigned seed = 7;
    int i, j, a, t, top;

    for (a = -AMAX - 5; a <= AMAX + 5; a++) {
        memset(height, 0, sizeof(height));
        memset(velocity, 0, sizeof(velocity));
        step(a);
        if (a > 1) check(velocity[0] < 0 && velocity[SAMPLES - 1] > 0, "moving right lifts the left side");
        for (i = 0; i < SAMPLES; i++)
            check(velocity[i] == -velocity[SAMPLES - 1 - i], "the push is not even");
        top = 0;
        t = settle(&top);
        check(t < 200, "never comes to rest");
    }
    memset(height, 0, sizeof(height));
    memset(velocity, 0, sizeof(velocity));
    for (i = 0; i < 4; i++) step(18);
    for (i = 0; i < 4; i++) step(-18);
    top = 0;
    t = settle(&top);
    printf("a firm shake: %d pixels high, still after %d ticks\n", top / 16, t);
    check(top >= 160, "a firm shake hardly moves the water");
    for (j = 0; j < 20000; j++) {
        seed = seed * 25173u + 13849u;
        if (!(seed >> 8 & 7)) kick(seed >> 4 & 31, (seed & 1) ? 110 : -110);
        if (!(seed >> 6 & 15)) tilt((seed & 1) ? 1 : -1);
        step((int)(seed >> 3 & 63) - 32);
        for (i = 0; i < SAMPLES; i++)
            check(height[i] >= -HMAX && height[i] <= HMAX, "height out of range in a storm");
    }
    top = 0;
    t = settle(&top);
    check(t < 400, "a storm never comes to rest");
    printf("%s %ld checks\n", failures ? "FAIL" : "PASS", checks);
    return failures != 0;
}
