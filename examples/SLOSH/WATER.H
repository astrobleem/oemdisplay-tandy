/* The water: SAMPLES columns on springs, each with a height and a speed. Heights are in
   1/16 of a pixel. Whole numbers only, and every step fits in 16 bits: an 8088 has no
   floating point. */
#define SAMPLES 24
#define HMAX 320            /* 20 pixels up or down */
#define VMAX 128            /* 8 pixels per tick */
#define AMAX 24             /* the hardest push from one move of the window */

static int height[SAMPLES], velocity[SAMPLES];

static int bound(int v, int lo, int hi)
{
    if (hi < lo) hi = lo;
    return v < lo ? lo : v > hi ? hi : v;
}

/* One tick. A window that starts moving right pushes its water up on the left. */
static void step(int acceleration)
{
    int i, v, here, right, left = height[0];
    int push, more;

    acceleration = bound(acceleration, -AMAX, AMAX);
    push = -acceleration * (SAMPLES - 1);
    more = 2 * acceleration;
    for (i = 0; i < SAMPLES; i++, push += more) {
        here = height[i];
        right = i < SAMPLES - 1 ? height[i + 1] : here;
        v = velocity[i] + push / 5 - here / 16 + (left + right - 2 * here) / 4;
        v = bound(v - v / 16, -VMAX, VMAX);
        /* Small numbers would stick instead of settling. */
        if (v > 0) v--;
        else if (v < 0) v++;
        if (here > 0 && here < 16) here--;
        else if (here < 0 && here > -16) here++;
        velocity[i] = v;
        left = height[i];
        height[i] = bound(here + v, -HMAX, HMAX);
    }
}

/* The keyboard's push: 1 is like moving the window right, -1 like moving it left. */
static void tilt(int dir)
{
    int i;

    for (i = 0; i < SAMPLES; i++)
        velocity[i] = bound(velocity[i] + dir * (2 * i - (SAMPLES - 1)), -VMAX, VMAX);
}

/* A poke or a pebble: one column and its neighbors, down for a positive amount. */
static void kick(int column, int amount)
{
    int i;

    for (i = column - 1; i <= column + 1; i++)
        if (i >= 0 && i < SAMPLES)
            velocity[i] = bound(velocity[i] + (i == column ? amount : amount / 2), -VMAX, VMAX);
}
