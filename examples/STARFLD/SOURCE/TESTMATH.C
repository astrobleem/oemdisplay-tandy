/*
 * TESTMATH.C - checks STARMATH.H, the very code the saver uses, for 160, 320 and 640 wide
 * screens. "int" is made 16 bits wide here, as it is on the 8088.
 *   python3 RUNHOST.PY
 */
#include <stdio.h>
#include <string.h>

static long checks, failures;

static void check(int ok, const char *what)
{
    checks++;
    if (!ok) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

#define int short
static int screenW;
#include "STARMATH.H"

static void testScreen(int width)
{
    long side[4] = {0, 0, 0, 0};
    long tick, n, drawn = 0, near_ = 0, streaks = 0, seeds = 0;
    STAR star;
    BOX b, s;

    screenW = width;
    buildTables();
    setShapes();
    for (n = RECYCLE_Z + 1; n < 256; n++)
        check(kx[n] > 0 && ky[n] > 0 && kx[n] <= kx[n - 1] && ky[n] <= ky[n - 1], "tables fall with distance");
    for (tick = 0; tick < 1024; tick++) {
        setVantage((unsigned long)tick);
        check(vpX >= width / 2 - width / 16 && vpX <= width / 2 + width / 16 && vpY >= 94 && vpY <= 106, "vanishing point stays near the middle");
    }
    memset(&star, 0, sizeof(star));
    seedStar(&star, 1);
    for (tick = 0; tick < 400000L; tick++) {
        setVantage((unsigned long)tick);
        star.z -= zoneStep[levelOf(star.z)];
        if (star.z < RECYCLE_Z || !projectStar(&star, &b)) {
            seedStar(&star, 0);
            seeds++;
            check(star.z == 255 && (star.x || star.y), "a new star starts far away and moves");
            continue;
        }
        drawn++;
        check(b.x >= 0 && b.y >= 0 && b.x + b.w <= width && b.y + b.h <= 200, "star inside the screen");
        if (levelOf(star.z) == LEVEL_NEAR) {
            near_++;
            side[(b.x > vpX) + 2 * (b.y > vpY)]++;
            if (streakFor(&b, &s)) {
                streaks++;
                check(s.x >= 0 && s.y >= 0 && s.x + s.w <= width && s.y + s.h <= 200, "streak inside the screen");
                check(s.x + s.w <= b.x || s.x >= b.x + b.w || s.y + s.h <= b.y || s.y >= b.y + b.h, "streak beside the star");
            }
        }
    }
    check(near_ * 8 > drawn && streaks > 0 && seeds > 1000, "a good share of the stars comes close");
    for (n = 0; n < 4; n++)
        check(side[n] * 100 > near_ * 18 && side[n] * 100 < near_ * 32, "close stars pass on all four sides alike");
    printf("%d wide: %ld stars drawn, %ld%% of them close, %ld new stars\n", (int)width, drawn, near_ * 100 / drawn, seeds);
}
#undef int

int main(void)
{
    int z, speed;

    testScreen(160);
    testScreen(320);
    testScreen(640);
    for (z = RECYCLE_Z; z < 256; z++)
        for (speed = 1; speed <= 3; speed++)
            check(zoneStep[levelOf((short)z)] * speed / 2 >= 1, "every star moves at every speed");
    printf("%s %ld checks\n", failures ? "FAIL" : "PASS", checks);
    return failures != 0;
}
