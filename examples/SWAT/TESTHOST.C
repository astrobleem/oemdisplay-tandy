/* Plays Fly Swat by itself and checks the rules. RUNHOST.PY compiles and runs it. */
#include <stdio.h>
#include <string.h>
#include "GAME.H"

static long checks;
static int failures;

static void check(int ok, const char *what)
{
    checks++;
    if (!ok && failures++ < 12) printf("FAIL %s\n", what);
}

static int same(FLY *a, FLY *b)
{
    return a->state == b->state && a->x == b->x && a->y == b->y && a->frame == b->frame
        && a->left == b->left && a->kind == b->kind;
}

/* Every tick must leave the table in order, with at most one fly drawn differently. */
static void look(GAME *g, GAME *was)
{
    int i, changed = 0;

    for (i = 0; i < NFLY; i++) {
        FLY *f = &g->fly[i];

        changed += !same(f, &was->fly[i]);
        if (f->state == FLY_NONE) continue;
        check(f->x >= FLY_W / 2 && f->x <= GW - FLY_W / 2, "a fly left the table sideways");
        check(f->y >= FLY_H / 2 && f->y <= GH - FLY_H / 2, "a fly left the table");
        check(f->tx >= 12 && f->tx <= GW - 12 && f->ty >= 10 && f->ty <= GH - 10, "a strange target");
        check(f->kind != KIND_BEE || f->food < 0, "a bee is after the food");
    }
    /* Besides the fly whose turn it was, nervous flies may only change from sitting to flying,
       and that shows on their own turn. */
    check(changed <= 1 + NFLY, "too many changes");
    changed = 0;
    for (i = 0; i < NFLY; i++) changed += g->fly[i].x != was->fly[i].x || g->fly[i].y != was->fly[i].y;
    check(changed <= 1, "two flies moved in one tick");
    changed = 0;
    for (i = 0; i < NFLY; i++) changed += g->fly[i].state != FLY_NONE && g->fly[i].kind == KIND_BEE;
    check(changed <= 1, "more than one bee");
    for (i = 0; i < NFOOD; i++) check(g->food[i].bites >= 0 && g->food[i].bites <= BITES, "bites");
    check(g->score >= 0 && g->score <= SCORE_MAX && g->best >= g->score, "score");
}

/* A player who aims at a fly every few ticks. Skill is the chance in ten to hit. */
static void play(unsigned seed, int skill, long most, long *score, int *round, long *ticks)
{
    GAME g, was;
    long t;
    int i, code;

    memset(&g, 0, sizeof(g));
    g.seed = seed;
    gNew(&g);
    for (t = 0; t < most && !g.over; t++) {
        was = g;
        gTick(&g, (int)(t * 7 % GW), (int)(t * 3 % GH));
        look(&g, &was);
        if (t % 9 || g.over) continue;
        for (i = 0; i < NFLY; i++)              /* the one that is eating first */
            if (g.fly[i].state == FLY_EAT) break;
        for (code = 0; i == NFLY && code < NFLY; code++)
            if (g.fly[code].state != FLY_NONE && g.fly[code].kind != KIND_BEE) i = code;
        if (i == NFLY || gRandom(&g, 10) >= skill) continue;
        was = g;
        code = gSwat(&g, g.fly[i].x, g.fly[i].y);
        check(code == SWAT_KILL || code == SWAT_HURT, "a sure hit missed");
        if (code == SWAT_KILL) check(g.score > was.score || g.score == SCORE_MAX, "no points for a hit");
    }
    *score = g.score;
    *round = g.round;
    *ticks = t;
}

static void place(GAME *g, int i, int kind, int x, int y)
{
    memset(&g->fly[i], 0, sizeof(FLY));
    g->fly[i].kind = kind;
    g->fly[i].state = FLY_SIT;
    g->fly[i].x = g->fly[i].tx = x;
    g->fly[i].y = g->fly[i].ty = y;
    g->fly[i].food = -1;
    g->fly[i].hp = kind == KIND_BLUE ? 2 : 1;
}

static void scoring(void)
{
    GAME g;
    int i;
    static const int want[6] = {10, 20, 30, 40, 40, 40};
    long total = 0;

    memset(&g, 0, sizeof(g));
    check(gSwat(&g, 50, 50) == SWAT_NONE, "a swat before the game");
    gNew(&g);
    for (i = 0; i < 6; i++) {
        place(&g, 0, KIND_HOUSE, 100, 100);
        check(gSwat(&g, 100 + HIT_X, 100 - HIT_Y) == SWAT_KILL, "the edge of the swatter");
        total += want[i];
        check(g.popPoints == want[i] && g.score == total, "combo points");
    }
    place(&g, 0, KIND_HOUSE, 100, 100);
    check(gSwat(&g, 101 + HIT_X, 100) == SWAT_MISS && g.combo == 0, "a miss ends the combo");
    check(gSwat(&g, 100, 100) == SWAT_KILL && g.popPoints == 10, "after a miss");
    for (i = 0; i < NFLY; i++) g.fly[i].state = FLY_NONE;
    g.spawnWait = 1000;
    for (i = 0; i < COMBO_TICKS; i++) gTick(&g, 0, 0);
    check(g.combo == 0, "a slow combo");
    place(&g, 0, KIND_BLUE, 60, 60);
    check(gSwat(&g, 60, 60) == SWAT_HURT && g.fly[0].state == FLY_AIR, "a bluebottle takes two");
    check(gSwat(&g, 60, 60) == SWAT_KILL && g.popPoints == 50, "the second hit");
    place(&g, 0, KIND_BEE, 80, 80);
    place(&g, 1, KIND_HOUSE, 86, 80);
    check(gSwat(&g, 80, 80) == SWAT_KILL, "the fly beside the bee counts");
    check(g.food[0].bites == 0 && gSwat(&g, 80, 80) == SWAT_BEE, "a bee");
    check(g.food[0].bites == BITES && gFoodLeft(&g) == NFOOD - 1 && !g.over, "the price of a bee");
    for (i = 0; i < 2; i++) {
        place(&g, 0, KIND_BEE, 80, 80);
        gSwat(&g, 80, 80);
    }
    check(g.over && !g.playing && (g.events & EV_OVER), "no food, no picnic");
    check(gSwat(&g, 80, 80) == SWAT_NONE, "a swat after the end");
    gNew(&g);
    g.score = SCORE_MAX - 5;
    place(&g, 0, KIND_HOUSE, 100, 100);
    gSwat(&g, 100, 100);
    check(g.score == SCORE_MAX && g.best == SCORE_MAX, "the score stops at the end");
    gNew(&g);
    g.food[0].bites = 1;
    g.food[2].bites = BITES;
    for (i = 0; i < ROUND_KILLS; i++) {
        check(g.round == 1, "round 1");
        place(&g, 0, KIND_HOUSE, 100, 100);
        gSwat(&g, 100, 100);
    }
    check(g.round == 2 && g.banner == BANNER_TICKS, "round 2");
    check(g.food[2].bites == 0 && g.food[0].bites == 1, "a fresh plate for the emptiest dish");
    g.paused = 1;
    i = g.fly[0].x;
    gTick(&g, 0, 0);
    check(g.banner == BANNER_TICKS && gSwat(&g, 100, 100) == SWAT_NONE, "pause");
}

int main(void)
{
    long score, ticks, idle = 0, good = 0, slow = 0, time = 0;
    int round, i;

    scoring();
    for (i = 1; i <= 40; i++) {
        play((unsigned)i * 977u, 0, 60000L, &score, &round, &ticks);
        check(ticks < 60000L && score == 0, "with nobody at the swatter the food is never gone");
        idle += ticks;
        play((unsigned)i * 977u, 9, 20000L, &score, &round, &ticks);
        check(round >= 3, "a sharp player gets nowhere");
        good += round;
        play((unsigned)i * 977u, 3, 20000L, &score, &round, &ticks);
        slow += round;
        time += ticks;
    }
    printf("nobody swats: the food lasts %ld seconds; a sharp player reaches round %ld, "
           "a slow one round %ld in %ld seconds\n", idle / 40 / 18, good / 40, slow / 40, time / 40 / 18);
    printf("%s %ld checks\n", failures ? "FAIL" : "PASS", checks);
    return failures != 0;
}
