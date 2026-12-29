/* The rules of Fly Swat. Whole numbers only and no Windows calls, so TESTHOST.C can play the
 * game on any computer. Everything is in pixels of the 320-wide screen: the table is GW by GH.
 *
 * Flies are lazy and quick: they sit, rub their legs, walk a few steps and then dart. At most
 * one fly does something in a tick, which is what keeps the game fast on an 8088. */
#define GW 300
#define GH 154
#define NFLY 5
#define NFOOD 3
#define NSPLAT 5
#define BITES 4                 /* a fly eats a quarter at a time */
#define FOOD_W 56
#define FOOD_H 32
#define FLY_W 16
#define FLY_H 12
#define HIT_X 12                /* how far from its middle a fly can be hit */
#define HIT_Y 10
#define DART 15                 /* pixels per step in the air */
#define DART_QUICK 21
#define WALK 3
#define EAT_STEPS 6             /* chews to a bite */
#define TOO_CLOSE 26            /* a swatter this close may send a fly off */
#define SPLAT_TICKS 45
#define POP_TICKS 18
#define BANNER_TICKS 26
#define COMBO_TICKS 26          /* two hits within this time make a combo */
#define MAX_COMBO 4
#define ROUND_KILLS 12
#define SCORE_MAX 999999L

enum { KIND_HOUSE, KIND_GREEN, KIND_BLUE, KIND_BEE, NKIND };
enum { FLY_NONE, FLY_SIT, FLY_WALK, FLY_EAT, FLY_AIR };
enum { SWAT_NONE, SWAT_MISS, SWAT_HURT, SWAT_KILL, SWAT_BEE };

/* What happened, for the sounds. The window clears it. */
#define EV_BUZZ  1
#define EV_KILL  2
#define EV_COMBO 4
#define EV_BITE  8
#define EV_ROUND 16
#define EV_GONE  32
#define EV_OVER  64
#define EV_HURT  128
#define EV_MISS  256

typedef struct {
    int kind, state, x, y;      /* x and y are its middle */
    int tx, ty, food;           /* where it is going; food is -1 for just a place */
    int wait, steps, hp, left, frame;
    int visits;                 /* a bee looks at a few places and goes home */
} FLY;

typedef struct { int life, x, y; } SPLAT;
typedef struct { int x, y, bites; } FOOD;

typedef struct {
    FLY fly[NFLY];
    SPLAT splat[NSPLAT];
    FOOD food[NFOOD];
    int turn, spawnWait, events;
    int playing, paused, over, round, kills, combo, comboTime, banner;
    int popLife, popPoints, popX, popY;
    long score, best;
    unsigned seed;
} GAME;

static const int kindPoints[NKIND] = {10, 25, 50, 0};
static const int foodPlace[NFOOD][2] = {{26, 100}, {122, 28}, {218, 100}};

static int gRandom(GAME *g, int n)
{
    g->seed = (g->seed * 25173u + 13849u) & 0xFFFFu;
    return (int)((g->seed >> 4) % (unsigned)n);
}

static int gClamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static int gDistance(int a, int b)
{
    return a < b ? b - a : a - b;
}

static int gFoodLeft(GAME *g)
{
    int i, n = 0;

    for (i = 0; i < NFOOD; i++)
        n += g->food[i].bites < BITES;
    return n;
}

/* Picks a place to go: often food, sometimes just another spot on the cloth. */
static void gAim(GAME *g, FLY *f)
{
    int i, pick, hungry = gRandom(g, 10) < 4 + (g->round < 5 ? g->round : 5);

    f->food = -1;
    f->tx = 14 + gRandom(g, GW - 28);
    f->ty = 12 + gRandom(g, GH - 24);
    if (f->kind == KIND_BEE && f->visits-- == 0) f->tx = f->x < GW / 2 ? 12 : GW - 12;
    if (f->kind == KIND_BEE || !hungry || !gFoodLeft(g)) return;
    pick = gRandom(g, gFoodLeft(g));
    for (i = 0; i < NFOOD; i++) {
        if (g->food[i].bites >= BITES || pick--) continue;
        f->food = i;
        f->tx = g->food[i].x + 10 + gRandom(g, FOOD_W - 20);
        f->ty = g->food[i].y + 8 + gRandom(g, FOOD_H - 16);
        return;
    }
}

static void gTakeOff(GAME *g, FLY *f)
{
    gAim(g, f);
    f->state = FLY_AIR;
    f->wait = 0;
    g->events |= EV_BUZZ;
}

static void gSit(GAME *g, FLY *f)
{
    f->state = FLY_SIT;
    f->frame = 0;
    f->steps = 2 + gRandom(g, 3);
    f->wait = 3 + gRandom(g, 8);
}

/* Moves up to `most` pixels toward the target. Returns 1 on arrival. */
static int gMove(FLY *f, int most)
{
    int dx = f->tx - f->x, dy = f->ty - f->y;
    int reach = gDistance(dx, 0) > gDistance(dy, 0) ? gDistance(dx, 0) : gDistance(dy, 0);

    if (dx) f->left = dx < 0;
    if (reach <= most) {
        f->x = f->tx;
        f->y = f->ty;
        return 1;
    }
    f->x += (int)((long)dx * most / reach);
    f->y += (int)((long)dy * most / reach);
    return 0;
}

static void gBite(GAME *g, int i)
{
    g->food[i].bites++;
    g->events |= EV_BITE;
    if (g->food[i].bites < BITES) return;
    g->events |= EV_GONE;
    if (gFoodLeft(g)) return;
    g->over = 1;
    g->playing = 0;
    g->events |= EV_OVER;
}

/* One fly does one thing. */
static void gAct(GAME *g, FLY *f)
{
    int slow;

    switch (f->state) {
    case FLY_AIR:
        f->frame = 1;
        if (!gMove(f, f->kind == KIND_GREEN ? DART_QUICK : DART)) break;
        if (f->kind == KIND_BEE && f->visits < 0) {
            f->state = FLY_NONE;
            break;
        }
        gSit(g, f);
        if (f->food >= 0 && g->food[f->food].bites < BITES) {
            f->state = FLY_EAT;
            f->steps = EAT_STEPS;
        }
        break;
    case FLY_SIT:
        if (f->steps-- > 0) {           /* rub the legs */
            f->frame ^= 2;
            f->wait = 2 + gRandom(g, 5);
        } else if (gRandom(g, 5) < 2) {
            f->state = FLY_WALK;
            f->steps = 3 + gRandom(g, 5);
            f->tx = gClamp(f->x + gRandom(g, 61) - 30, 12, GW - 12);
            f->ty = gClamp(f->y + gRandom(g, 41) - 20, 10, GH - 10);
        } else {
            gTakeOff(g, f);
        }
        break;
    case FLY_WALK:
        f->frame ^= 2;
        f->wait = 1;
        if (gMove(f, WALK) || --f->steps <= 0) gSit(g, f);
        break;
    case FLY_EAT:
        slow = 12 - g->round;
        f->frame ^= 2;
        f->wait = slow < 2 ? 2 : slow;
        if (g->food[f->food].bites >= BITES) {
            gTakeOff(g, f);
        } else if (--f->steps <= 0) {
            gBite(g, f->food);
            f->steps = EAT_STEPS;
            if (gRandom(g, 3)) gTakeOff(g, f);
        }
        break;
    }
}

static int gKind(GAME *g)
{
    int i, r = gRandom(g, 20);

    for (i = 0; i < NFLY; i++)          /* one bee at a time is plenty */
        if (g->fly[i].state != FLY_NONE && g->fly[i].kind == KIND_BEE && r > 15) r = 0;

    if (g->round < 2) return KIND_HOUSE;
    if (g->round == 2) return r < 12 ? KIND_HOUSE : r < 17 ? KIND_GREEN : KIND_BEE;
    return r < 7 ? KIND_HOUSE : r < 12 ? KIND_GREEN : r < 16 ? KIND_BLUE : KIND_BEE;
}

/* A new fly comes in over an edge of the table. */
static void gArrive(GAME *g, FLY *f)
{
    int side = gRandom(g, 4);

    f->kind = gKind(g);
    f->hp = f->kind == KIND_BLUE ? 2 : 1;
    f->visits = 3 + gRandom(g, 3);
    f->x = side == 0 ? 9 : side == 1 ? GW - 9 : 12 + gRandom(g, GW - 24);
    f->y = side == 2 ? 7 : side == 3 ? GH - 7 : 10 + gRandom(g, GH - 20);
    f->frame = 1;
    f->left = f->x > GW / 2;
    gTakeOff(g, f);
}

static void gReset(GAME *g)
{
    int i;

    for (i = 0; i < NFLY; i++) g->fly[i].state = FLY_NONE;
    for (i = 0; i < NSPLAT; i++) g->splat[i].life = 0;
    for (i = 0; i < NFOOD; i++) {
        g->food[i].x = foodPlace[i][0];
        g->food[i].y = foodPlace[i][1];
        g->food[i].bites = 0;
    }
    g->playing = g->paused = g->over = 0;
    g->kills = g->combo = g->comboTime = g->popLife = g->events = 0;
    g->round = 1;
    g->turn = g->spawnWait = g->banner = 0;
    g->score = 0L;
}

static void gNew(GAME *g)
{
    gReset(g);
    g->playing = 1;
    g->banner = BANNER_TICKS;
}

/* One tick, with the swatter at px, py. At most one fly changes. */
static void gTick(GAME *g, int px, int py)
{
    FLY *f;
    int i, k, count = 0, room = -1, want = 2 + g->round / 2;

    if (!g->playing || g->paused) return;
    if (g->comboTime && --g->comboTime == 0) g->combo = 0;
    if (g->popLife) g->popLife--;
    if (g->banner) g->banner--;
    for (i = 0; i < NSPLAT; i++)
        if (g->splat[i].life) g->splat[i].life--;
    for (i = 0; i < NFLY; i++) {
        f = &g->fly[i];
        if (f->state == FLY_NONE) {
            room = i;
            continue;
        }
        count++;
        if (f->wait) f->wait--;
        /* Greenbottles watch the swatter, and from round 4 on everybody does. */
        if (f->state != FLY_AIR && (f->kind == KIND_GREEN || g->round >= 4) && f->kind != KIND_BEE
            && gDistance(px, f->x) < TOO_CLOSE && gDistance(py, f->y) < TOO_CLOSE && gRandom(g, 9) == 0)
            gTakeOff(g, f);
    }
    if (want > NFLY) want = NFLY;
    if (g->spawnWait) {
        g->spawnWait--;
    } else if (count < want && room >= 0) {
        gArrive(g, &g->fly[room]);
        g->spawnWait = g->round < 10 ? 13 - g->round : 3;
        return;
    }
    for (k = 0; k < NFLY; k++) {
        i = (g->turn + k) % NFLY;
        f = &g->fly[i];
        if (f->state == FLY_NONE || f->wait) continue;
        gAct(g, f);
        g->turn = (i + 1) % NFLY;
        return;
    }
}

static void gSplat(GAME *g, int x, int y)
{
    int i, oldest = 0;

    for (i = 1; i < NSPLAT; i++)
        if (g->splat[i].life < g->splat[oldest].life) oldest = i;
    g->splat[oldest].life = SPLAT_TICKS;
    g->splat[oldest].x = gClamp(x, 14, GW - 14);
    g->splat[oldest].y = gClamp(y, 9, GH - 9);
}

/* A new round: somebody brings a fresh plate for the dish that needs it most. */
static void gRound(GAME *g)
{
    int i, worst = 0;

    if (g->round < 99) g->round++;
    for (i = 1; i < NFOOD; i++)
        if (g->food[i].bites > g->food[worst].bites) worst = i;
    g->food[worst].bites = 0;
    g->banner = BANNER_TICKS;
    g->events |= EV_ROUND;
}

/* The swatter comes down at x, y. Returns what it hit. */
static int gSwat(GAME *g, int x, int y)
{
    FLY *f;
    int i, d, hit = -1, close = 1000, times;

    if (!g->playing || g->paused) return SWAT_NONE;
    for (i = 0; i < NFLY; i++) {
        f = &g->fly[i];
        if (f->state == FLY_NONE || gDistance(x, f->x) > HIT_X || gDistance(y, f->y) > HIT_Y) continue;
        /* With a bee next to a fly, the fly counts. */
        d = gDistance(x, f->x) + gDistance(y, f->y) + (f->kind == KIND_BEE ? 100 : 0);
        if (d < close) {
            close = d;
            hit = i;
        }
    }
    if (hit < 0) {
        g->combo = g->comboTime = 0;
        g->events |= EV_MISS;
        return SWAT_MISS;
    }
    f = &g->fly[hit];
    if (--f->hp > 0) {
        g->events |= EV_HURT;
        gTakeOff(g, f);
        return SWAT_HURT;
    }
    f->state = FLY_NONE;
    g->spawnWait = 4 + gRandom(g, 6);
    gSplat(g, f->x, f->y);
    if (f->kind == KIND_BEE) {          /* the other bees take a whole dish */
        g->combo = g->comboTime = 0;
        for (i = 0; i < NFOOD; i++) {
            if (g->food[i].bites >= BITES) continue;
            g->food[i].bites = BITES - 1;
            gBite(g, i);
            break;
        }
        return SWAT_BEE;
    }
    if (g->combo < MAX_COMBO) g->combo++;
    g->comboTime = COMBO_TICKS;
    times = g->combo;
    g->popPoints = kindPoints[f->kind] * times;
    g->popLife = POP_TICKS;
    g->popX = f->x;
    g->popY = f->y;
    g->score += g->popPoints;
    if (g->score > SCORE_MAX) g->score = SCORE_MAX;
    if (g->score > g->best) g->best = g->score;
    g->events |= times > 1 ? EV_KILL | EV_COMBO : EV_KILL;
    if (++g->kills % ROUND_KILLS == 0) gRound(g);
    return SWAT_KILL;
}
