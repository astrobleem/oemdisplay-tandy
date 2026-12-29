/*
 * STARMATH.H - where the stars are and how big they look. No Windows calls: STARFLD.C
 * uses it on the 8088 and TESTMATH.C checks the same code on any computer.
 * The file that includes it supplies screenW.
 */

#define RECYCLE_Z 24
#define DIM_Z 190
#define LIGHT_Z 150
#define WHITE_Z 110
#define TWO_Z 66
#define STREAK_V 4

/* Depth levels from far to near; the nearest one leaves a streak. */
enum {LEVEL_DIM,LEVEL_LIGHT,LEVEL_WHITE,LEVEL_TWO,LEVEL_NEAR};
typedef struct {int x,y,z,tint,credit,ex,ey,ew,eh;} STAR;
typedef struct {int x,y,w,h;} BOX;

static unsigned short rng = 27183;
static int kx[256], ky[256];
static int vpX, vpY;                    /* vanishing point */
static int twoW, twoH, threeW, threeH, streakLen;

static unsigned random16(void)
{
    rng = (unsigned short)(rng * 25173U + 13849U);
    return rng;
}

static void seedStar(STAR *p, int first)
{
    p->x = (int)(random16() % 255U) - 127;
    p->y = (int)(random16() % 255U) - 127;
    /* A star that starts far out leaves the screen while it is still small. Two of three
       start near the middle, so that they grow and rush past. */
    if ((random16() >> 8) % 3U) {
        p->x /= 3;
        p->y /= 3;
    }
    if (!p->x && !p->y)
        p->x = 1;
    p->z = first ? 64 + (int)(random16() % 192U) : 255;
    /* About one star in five is tinted; the tint index is 1, 2 or 3. */
    p->tint = 0;
    if ((random16() >> 8) % 5U == 0U)
        p->tint = 1 + (int)((random16() >> 8) % 3U);
    p->ew = 0;
    p->credit = 0;
}

/* Reciprocal tables: kx[z] = 256 * half width / z and ky[z] = 256 * 100 / z.
   A star then projects with one multiply and one shift. */
static void buildTables(void)
{
    int z;
    long halfW = (long)(screenW / 2);
    for (z = 0; z < 256; z++) {
        kx[z] = z < RECYCLE_Z ? 0 : (int)(halfW * 256L / z);
        ky[z] = z < RECYCLE_Z ? 0 : (int)(100L * 256L / z);
    }
}

/* Round in every mode: 160 has pixels twice as wide, 640 half as wide. */
static void setShapes(void)
{
    if (screenW <= 160) {
        twoW = 1; twoH = 2; threeW = 2; threeH = 3; streakLen = 3;
    } else if (screenW >= 640) {
        twoW = 4; twoH = 2; threeW = 7; threeH = 3; streakLen = 12;
    } else {
        twoW = 2; twoH = 2; threeW = 4; threeH = 3; streakLen = 6;
    }
}

static int levelOf(int z)
{
    if (z >= DIM_Z)
        return LEVEL_DIM;
    if (z >= LIGHT_Z)
        return LEVEL_LIGHT;
    if (z >= WHITE_Z)
        return LEVEL_WHITE;
    if (z >= TWO_Z)
        return LEVEL_TWO;
    return LEVEL_NEAR;
}

/* Per depth level, from far to near: how often a star is updated (weight) and how
   far its z falls on each update. Far stars cross quickly and are rarely updated;
   near stars take small steps and are updated often, so they stay smooth. */
static int zoneWeight[5] = {1, 1, 2, 3, 4};
static int zoneStep[5] = {6, 5, 3, 2, 2};

/* Projects the star and sizes its box for its depth. Returns 1 when on screen. */
static int projectStar(STAR *p, BOX *b)
{
    int level = levelOf(p->z);
    b->x = vpX + (int)(((long)p->x * kx[p->z]) >> 8);
    b->y = vpY + (int)(((long)p->y * ky[p->z]) >> 8);
    b->w = 1;
    b->h = 1;
    if (level == LEVEL_TWO) {
        b->w = twoW;
        b->h = twoH;
    } else if (level == LEVEL_NEAR) {
        b->w = threeW;
        b->h = threeH;
    }
    return b->x >= 0 && b->y >= 0 && b->x + b->w <= screenW && b->y + b->h <= 200;
}

/* A near star trails a short bar toward the vanishing point, along the
   direction it came from: horizontal when it is further out sideways. */
static int streakFor(BOX *body, BOX *s)
{
    int dx = body->x - vpX;
    int dy = body->y - vpY;
    int ax = dx < 0 ? -dx : dx;
    int ay = dy < 0 ? -dy : dy;
    if (ax >= ay) {
        s->w = streakLen;
        s->h = 1;
        s->x = dx > 0 ? body->x - streakLen : body->x + body->w;
        s->y = body->y + body->h / 2;
    } else {
        s->w = 1;
        s->h = STREAK_V;
        s->x = body->x + body->w / 2;
        s->y = dy > 0 ? body->y - STREAK_V : body->y + body->h;
    }
    return s->x >= 0 && s->y >= 0 && s->x + s->w <= screenW && s->y + s->h <= 200;
}

static void setVantage(unsigned long ticks)
{
    /* The vanishing point swings slowly: about a minute per cycle, a sixteenth
       of the width sideways and six lines vertically. */
    int phase = (int)(ticks & 1023UL);
    int second = (phase + 256) & 1023;
    int tri = phase < 512 ? phase : 1024 - phase;
    int tri2 = second < 512 ? second : 1024 - second;
    vpX = screenW / 2 + ((tri - 256) * (screenW / 16)) / 256;
    vpY = 100 + ((tri2 - 256) * 6) / 256;
}
