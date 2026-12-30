/* Ratmosphere - lógica do jogo. Veja game.h. */
#include "game.h"
#include "effects.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define ANCH 1
#define ROPE 2.0f
enum { WING_MID_ = 0, WING_UP_ = 1, WING_DOWN_ = 2 };   /* mesma ordem de sprites.h */

/* parâmetros (DEFAULTS do jogo web) */
#define P_GRAVITY   GAME_GRAVITY
#define P_FLAP      112.0f
#define P_AIR_ACCEL 165.0f
#define P_MAX_AIR   75.0f
#define P_AIR_DRAG  34.0f
#define P_CHAIN_SLAP 1.0f
#define P_CHAIN_COOL 2.0f

#define GROUND_ACCEL 600.0f
#define GROUND_FRICTION 640.0f
#define WALK_SPEED (1.5f * P_MAX_AIR)
#define MAX_RISE 158.0f
#define FLAP_PUSH 16.0f
#define FLAP_ANIM 0.24f
#define FLAP_CD 0.09f
#define DASH_SPEED 192.0f
#define DASH_TIME 0.13f
#define DASH_TIME_V 0.26f
#define DASH_TIME_U 0.13f
#define INERTIA_DECAY 110.0f
#define DASH_RELOAD 1.5f
#define DASH_CD 0.35f
#define DASH_ANG (20.0f * 3.14159265f / 180.0f)
#define GRACE 1.5f

/* balões com escala 1: dimensões já resolvidas (balloonDims(1) do jogo web) */
#define BAL_W 7
#define BAL_H 8
#define BAL_BH 7
#define BAL_LX (-2)
#define BAL_RX 3
#define BAL_CTR 1

Solid g_solids[MAX_SOLIDS];
int g_nsolids;
Solid g_pits[2];
int g_npits;
Mouse g_mice[GAME_MAX_MICE];
float g_clock;
float g_shake;

Phase g_phase = PH_PLAY;
Opts g_opts = { 0, MODE_TIME, 5, 3, 0 };
float g_matchT, g_simT, g_overT;
int g_menu_row;
Result g_results[GAME_MAX_MICE];
int g_nresults;
char g_over_title[32], g_over_msg[40];
Popup g_popups[8];
int g_npopups;
const char *const GAME_COLOR_NAMES[GAME_MAX_MICE] = { "AZUL", "ROSA", "LARANJA", "VERDE" };
SfxEvent g_sfx[SFX_QUEUE];
int g_nsfx;
static void sfx(int id, int arg) { if (g_nsfx < SFX_QUEUE) { g_sfx[g_nsfx].id = id; g_sfx[g_nsfx].arg = arg; g_nsfx++; } }
static const int TIMES[4] = { 1, 2, 3, 5 };      /* durações da partida (min) */
static const int LIVES_OPT[4] = { 3, 5, 7, 9 };  /* vidas por ratinho */

static unsigned rng_state = 2463534242u;
static float rndf(void)
{
    rng_state ^= rng_state << 13; rng_state ^= rng_state >> 17; rng_state ^= rng_state << 5;
    return (float)(rng_state >> 8) / 16777216.0f;
}

float game_rndf(void) { return rndf(); }
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static float approachf(float v, float t, float d) { return v < t ? fminf(v + d, t) : fmaxf(v - d, t); }
static float sgnf(float v) { return v > 0 ? 1.0f : (v < 0 ? -1.0f : 0.0f); }
static float jsround(float v) { return floorf(v + 0.5f); }

/* ---------- fase ---------- */
static void add(float x, float y, float w, float h, SolidType t)
{
    if (g_nsolids >= MAX_SOLIDS) return;                         /* nunca acontece: tests/match_test.c confere o limite */
    Solid *s = &g_solids[g_nsolids++];
    memset(s, 0, sizeof *s);
    s->x = x; s->y = y; s->w = w; s->h = h; s->t = t;
}

typedef struct { float x, y; } Spawn;
static Spawn spawns[8];
static int nspawns;

/* tijolo; ax/aw = a "arte" (parte visível na tela). Plataformas flutuantes com pelo menos 16 px de arte viram pontos de nascimento. */
static void brick(float x, float y, float w, float h, float ax, float aw)
{
    add(x, y, w, h, T_BRICK);
    if (y < 200 && aw >= 16 && nspawns < 8) {
        spawns[nspawns].x = ax + aw / 2 - 4;
        spawns[nspawns].y = y - 8;
        nspawns++;
    }
}

int game_spawn_count(void) { return nspawns; }
void game_spawn_get(int i, float *x, float *y) { *x = spawns[i].x; *y = spawns[i].y; }

/* As duas fases existem também no jogo web (levelData) e em src/scenery.c (fundo); tests/ref_scenery.js compara os três. */
static void build_level(void)
{
    g_nsolids = 0;
    nspawns = 0;
    memset(g_pits, 0, sizeof g_pits);
    g_npits = 0;
    add(-32, -24, 384, 24, T_WALL);
    if (g_opts.level == 0) {
        /* a fase do jogo web (256 px) ocupa o centro, deslocada em +32; as bordas ganham chão e uma plataforma de cada lado */
        add(-32, 208, 112, 16, T_BRICK);
        add(104, 208, 40, 16, T_BRICK);
        add(176, 208, 40, 16, T_BRICK);
        add(240, 208, 112, 16, T_BRICK);
        brick(70, 160, 28, 8, 70, 28);
        brick(222, 160, 28, 8, 222, 28);
        brick(144, 112, 32, 8, 144, 32);
        brick(58, 72, 20, 8, 58, 20);
        brick(242, 72, 20, 8, 242, 20);
        brick(10, 112, 26, 8, 10, 26);                           /* novas: espelhadas em torno de x = 160 */
        brick(284, 112, 26, 8, 284, 26);
        for (int i = 0; i < 4; i++) add(144 + 8 * i, 208, 8, 8, T_RUBBER);
        for (int i = 0; i < 4; i++) add(144 + 8 * i, 216, 8, 8, T_RUBBER);
        add(92, 128, 8, 8, T_RUBBER);
        add(100, 128, 8, 8, T_RUBBER);
        add(212, 128, 8, 8, T_RUBBER);
        add(220, 128, 8, 8, T_RUBBER);
        add(96, 20, 8, 8, T_SPIKE);
        add(216, 20, 8, 8, T_SPIKE);
        for (int x = 0; x < SCR_W; x += 8) add((float)x, 0, 8, 8, T_CHAIN);
        g_npits = 2;
        g_pits[0].x = 80;  g_pits[0].y = 214; g_pits[0].w = 24; g_pits[0].h = 40;
        g_pits[1].x = 216; g_pits[1].y = 214; g_pits[1].w = 24; g_pits[1].h = 40;
    } else {
        /* fase 2: chão inteiro, correntes penduradas, espinhos no teto e no chão, anel de gosma no meio, sem lava */
        add(-32, 216, 384, 8, T_BRICK);
        brick(-32, 128, 56, 8, 0, 24);                           /* plataformas das bordas: continuam fora da tela, como o chão */
        brick(296, 128, 56, 8, 296, 24);
        brick(48, 168, 80, 8, 48, 80);
        brick(192, 168, 80, 8, 192, 80);
        brick(88, 176, 8, 16, 88, 8);                            /* pilares sob as plataformas */
        brick(224, 176, 8, 16, 224, 8);
        static const int RUB[10][2] = { { 19, 10 }, { 20, 10 }, { 18, 11 }, { 20, 11 }, { 21, 11 }, { 18, 12 }, { 19, 12 }, { 21, 12 }, { 19, 13 }, { 20, 13 } };
        for (int i = 0; i < 10; i++) add(RUB[i][0] * 8, RUB[i][1] * 8, 8, 8, T_RUBBER);
        for (int c = 18; c <= 21; c++) add(c * 8, 8, 8, 8, T_SPIKE);            /* teto: pontas para baixo */
        for (int c = 15; c <= 24; c++) add(c * 8, 208, 8, 8, T_SPIKE);          /* chão: pontas para cima (só o desenho muda) */
        static const int CH[4][2] = { { 5, 10 }, { 11, 4 }, { 28, 4 }, { 34, 10 } };   /* coluna, última linha */
        for (int k = 0; k < 4; k++) for (int r = 1; r <= CH[k][1]; r++) {
            add(CH[k][0] * 8, r * 8, 8, 8, T_CHAIN);
            if (r == CH[k][1] && g_nsolids > 0) g_solids[g_nsolids - 1].lock = 1;     /* o último elo é o bloco */
        }
        for (int x = 0; x < SCR_W; x += 8) add((float)x, 0, 8, 8, T_CHAIN);
    }
}

/* ---------- retângulos ---------- */
static float balx(const Mouse *m, int i)
{
    float base = i ? BAL_RX : BAL_LX;
    return jsround(base + (BAL_CTR - base) * m->cen);
}

int game_balx(const Mouse *m, int i) { return (int)balx(m, i); }

int game_wing_frame(const Mouse *m)
{
    if (m->state == S_FALLING || m->state == S_PLUNGE) return ((int)floorf(g_clock * 12)) % 2 ? WING_UP_ : WING_MID_;
    if (m->state == S_DOWN) return WING_DOWN_;
    if (m->flapT > 0) {
        const float el = FLAP_ANIM - m->flapT;
        return el < 0.08f ? WING_UP_ : el < 0.14f ? WING_MID_ : WING_DOWN_;
    }
    if (m->grounded) return WING_DOWN_;
    if (m->vy < -14) return WING_DOWN_;
    if (m->vy > 40) return WING_UP_;
    return WING_MID_;
}

int game_ring_frame(const Mouse *m)
{
    if (!m->ring_on) return -1;
    const int k = (int)floorf((g_clock - m->ring_t0) / 0.05f);
    return (k >= 0 && k < 3) ? k : -1;
}

int game_legs(const Mouse *m)
{
    return (m->grounded && fabsf(m->vx) > 6) ? ((int)floorf(m->walkT / 0.11f)) % 2 : 0;
}

int game_idle_blink(const Mouse *m, int look)
{
    const int idle = m->state == S_ALIVE && m->grounded && fabsf(m->vx) < 6;
    return idle && fmodf(g_clock + look * 1.37f, 3.2f) < 0.13f;
}

int game_rects(const Mouse *m, int scenery, Rect out[3])
{
    int n = 0;
    out[n].kind = R_BODY; out[n].i = 0; out[n].ox = 1; out[n].oy = 1; out[n].w = 6; out[n].h = 7; n++;
    if (m->state == S_ALIVE) {
        for (int i = 0; i < 2; i++) if (m->balloons[i]) {
            Rect *q = &out[n++];
            q->kind = R_BAL; q->i = i;
            q->ox = balx(m, i) + 1; q->oy = ANCH - ROPE - BAL_H; q->w = BAL_W - 2; q->h = BAL_BH;
            if (scenery) { q->ox += q->w / 4; q->oy += q->h / 4; q->w /= 2; q->h /= 2; }
        }
    }
    return n;
}

static int overlaps(const Mouse *m, const Rect *r, const Solid *sd, float pad)
{
    return m->x + r->ox - pad < sd->x + sd->w && m->x + r->ox + r->w + pad > sd->x &&
           m->y + r->oy - pad < sd->y + sd->h && m->y + r->oy + r->h + pad > sd->y;
}

/* ---------- ciclo de vida ---------- */
static const int BC_OF[GAME_MAX_MICE] = { 8, 12, 14, 10 };          /* cor dos balões de cada vaga */
static const float AI_T0[GAME_MAX_MICE] = { 0.2f, 0.0f, 0.8f, 0.4f };
static const float AI_TGT0[GAME_MAX_MICE] = { 130, 130, 135, 120 };

int game_nactive(void) { return g_opts.bots + 1; }

static int pick_spawn(const Mouse *m)
{
    int ok[8], nok = 0, free_[8], nfree = 0;
    for (int i = 0; i < nspawns; i++)
        if (!(m->hist[0] == i && m->hist[1] == i)) ok[nok++] = i;       /* no máx. 2x seguidas no mesmo ponto */
    for (int k = 0; k < nok; k++) {                                       /* prefere pontos sem ninguém em cima */
        const int i = ok[k];
        int busy = 0;
        for (int j = 0; j < GAME_MAX_MICE; j++) {
            const Mouse *o = &g_mice[j];
            if (o != m && o->state == S_ALIVE && fabsf(o->x - spawns[i].x) < 24 && fabsf(o->y - spawns[i].y) < 24) busy = 1;
        }
        if (!busy) free_[nfree++] = i;
    }
    if (nfree) return free_[(int)(rndf() * nfree) % nfree];
    return ok[(int)(rndf() * nok) % nok];
}

static void respawn(Mouse *m)
{
    if (m->out) { m->state = S_OUT; m->balloons[0] = m->balloons[1] = 0; return; }
    m->chainHeat = 0; m->stun = 0;
    const int pick = pick_spawn(m);
    m->hist[1] = m->hist[0]; m->hist[0] = pick;
    m->x = spawns[pick].x; m->y = spawns[pick].y; m->vx = 0; m->vy = 0;
    m->facing = m->x < SCR_W / 2 - 4 ? 1 : -1;
    m->state = S_ALIVE; m->balloons[0] = m->balloons[1] = 1; m->cen = 0;
    m->grounded = 0; m->flapT = 0; m->flapCd = 0; m->stabCd = 0; m->downT = 0;
    m->blink = 1.2f;
    m->ba_cl = m->ba_cd = m->ba_pl = m->ba_pd = 0;
    m->ring_on = 0; m->plopped = 0;
}

void game_respawn(void) { respawn(&g_mice[0]); }

static void reset_all(void)
{
    fx_clear();
    g_npopups = 0;
    g_matchT = (float)(g_opts.minutes * 60);
    g_simT = 0;
    for (int i = 0; i < GAME_MAX_MICE; i++) g_mice[i].state = S_GONE;    /* ninguém ocupa nenhum ponto ao sortear */
    for (int i = 0; i < GAME_MAX_MICE; i++) {
        Mouse *m = &g_mice[i];
        m->score = 0; m->lives = g_opts.lives; m->out = 0; m->lastAtk = -1;
        respawn(m);
    }
    if (g_phase == PH_OVER) g_phase = PH_PLAY;
}

static int clampi(int v, int a, int b);
void game_set_level(int n)
{
    g_opts.level = clampi(n, 0, GAME_NUM_LEVELS - 1);
    build_level();
    reset_all();
}

void game_init(unsigned seed)
{
    if (seed) rng_state = seed;
    g_clock = 0;
    g_shake = 0;
    g_overT = 0;
    g_menu_row = 0;
    g_phase = PH_PLAY;
    g_opts.bots = 0; g_opts.mode = MODE_TIME; g_opts.minutes = 5; g_opts.lives = 3; g_opts.level = 0;
    build_level();
    for (int i = 0; i < GAME_MAX_MICE; i++) {
        Mouse *m = &g_mice[i];
        memset(m, 0, sizeof *m);
        m->look = i; m->bc = BC_OF[i];
        m->ctl = i == 0 ? 0 : -1;
        m->lastAtk = -1;
        m->aiT = AI_T0[i]; m->aiTgt = AI_TGT0[i];
        m->hist[0] = m->hist[1] = -1;
    }
    reset_all();
}

/* ---------- pontuação e fim de partida ---------- */
static int humans_count(void)
{
    int n = 0;
    for (int i = 0; i < game_nactive(); i++) if (g_mice[i].ctl >= 0) n++;
    return n;
}

/* modo tempo: quem acertou por último (nos últimos 8 s) ganha 1 ponto; modo vidas: cada queda custa 1 vida */
static void on_death(Mouse *m)
{
    if (g_opts.mode == MODE_LIVES) {
        if (m->lives <= 0) m->out = 1;                      /* "vida zero": com o contador em 0 o ratinho ainda joga; morrer agora elimina */
        else m->lives--;
        if (g_npopups < 8) { Popup *p = &g_popups[g_npopups++]; p->mouse = (int)(m - g_mice); p->t = 0; p->val = m->lives; p->white = 1; p->fixed = 1; p->x = m->x; p->y = m->y; }
        m->lastAtk = -1;
        return;
    }
    if (m->lastAtk >= 0 && &g_mice[m->lastAtk] != m && g_simT - m->lastAtkT < 8) {
        Mouse *a = &g_mice[m->lastAtk];
        a->score++;
        if (g_npopups < 8) { Popup *p = &g_popups[g_npopups++]; p->mouse = m->lastAtk; p->t = 0; p->val = a->score; p->white = 0; p->fixed = 0; p->x = p->y = 0; }
        if (a->ctl >= 0) sfx(SFX_POINT, 0);
    }
    m->lastAtk = -1;
}

static void make_results(int lives)
{
    const int n = game_nactive();
    g_nresults = n;
    for (int i = 0; i < n; i++) {
        g_results[i].look = g_mice[i].look;
        g_results[i].val = lives ? g_mice[i].lives : g_mice[i].score;
        g_results[i].me = g_mice[i].ctl >= 0;
        g_results[i].alive = !g_mice[i].out;
    }
    for (int i = 1; i < n; i++) {                       /* ordena por valor (decrescente), estável */
        const Result r = g_results[i];
        int j = i - 1;
        while (j >= 0 && g_results[j].val * 2 + g_results[j].alive < r.val * 2 + r.alive) { g_results[j + 1] = g_results[j]; j--; }
        g_results[j + 1] = r;
    }
}

static void end_match(void)                             /* modo tempo */
{
    g_matchT = 0; g_phase = PH_OVER; g_overT = 0;
    sfx(SFX_ALARM, 0);
    snprintf(g_over_title, sizeof g_over_title, "TEMPO ESGOTADO");
    make_results(0);
    int tops = 0;
    for (int i = 0; i < g_nresults; i++) if (g_results[i].val == g_results[0].val) tops++;
    if (tops > 1) snprintf(g_over_msg, sizeof g_over_msg, "EMPATE!");
    else snprintf(g_over_msg, sizeof g_over_msg, "%s VENCEU!", GAME_COLOR_NAMES[g_results[0].look]);
}

static void check_lives_end(void)                       /* modo vidas */
{
    const int act = game_nactive();
    int alive = 0, humans_alive = 0, last = -1;
    for (int i = 0; i < act; i++)
        if (g_mice[i].state != S_OUT) { alive++; last = i; if (g_mice[i].ctl >= 0) humans_alive++; }
    if (humans_alive > 0 && (alive > 1 || act == 1)) return;
    g_phase = PH_OVER; g_overT = 0;
    snprintf(g_over_title, sizeof g_over_title, "FIM DE PARTIDA");
    make_results(1);
    sfx(alive == 1 && g_mice[last].ctl >= 0 ? SFX_WIN : SFX_LOSE, 0);
    if (alive == 1) snprintf(g_over_msg, sizeof g_over_msg, "%s VENCEU!", GAME_COLOR_NAMES[g_mice[last].look]);
    else if (alive == 0) snprintf(g_over_msg, sizeof g_over_msg, "EMPATE!");
    else if (humans_count() == 1) {
        int h = 0;
        for (int i = 0; i < act; i++) if (g_mice[i].ctl >= 0) h = i;
        snprintf(g_over_msg, sizeof g_over_msg, "%s PERDEU", GAME_COLOR_NAMES[g_mice[h].look]);
    } else snprintf(g_over_msg, sizeof g_over_msg, "BOTS VENCERAM");
}

static void pop_balloon(Mouse *m, int i)
{
    if (m->state != S_ALIVE || !m->balloons[i]) return;
    m->balloons[i] = 0;
    sfx(SFX_POP, 0);
    fx_burst(m->x + balx(m, i) + BAL_W / 2.0f, m->y + ANCH - ROPE - BAL_H + BAL_BH / 2.0f, m->bc);
    if (!m->balloons[0] && !m->balloons[1]) { m->state = S_FALLING; m->grounded = 0; m->flapT = 0; m->blink = 0; }
    else m->blink = GRACE;
}

void game_pop_one(void)
{
    if (g_mouse.balloons[1]) pop_balloon(&g_mouse, 1);
    else if (g_mouse.balloons[0]) pop_balloon(&g_mouse, 0);
}

static void end_dash(Mouse *m) { m->dashT = 0; m->dashV = 0; m->dashU = 0; }
static void recharge_dash(Mouse *m)
{
    if (!m->dashUsed || m->state != S_ALIVE) return;
    m->dashUsed = 0;
    m->ring_on = 1; m->ring_t0 = g_clock;
    if (m->ctl >= 0) sfx(SFX_RECHARGE, 0);
}

static void do_flap(Mouse *m, int dir, int nb)
{
    m->vy = clampf((m->vy > 0 ? m->vy * 0.25f : m->vy) - P_FLAP * (nb == 1 ? 0.9f : 1.0f), -MAX_RISE, 300);
    if (dir) m->vx = clampf(m->vx + dir * FLAP_PUSH, -P_MAX_AIR, P_MAX_AIR);
    m->grounded = 0;
    m->flapT = FLAP_ANIM;
    m->flapCd = FLAP_CD;
    fx_puff(m->x + 3, m->y + 7, 2, 8, 1);
    if (m->ctl >= 0) sfx(SFX_FLAP, 0);
}

Input game_make_input_for(int slot, int left, int right, int up, int down, int flap_edge, int dash_edge)
{
    Input in;
    memset(&in, 0, sizeof in);
    in.dir = (right ? 1 : 0) - (left ? 1 : 0);
    in.flap = flap_edge;
    if (dash_edge) {
        if (down) in.dashY = 1;
        else if (up) in.dashU = 1;
        else in.dash = in.dir ? in.dir : g_mice[slot].facing;
    }
    return in;
}

Input game_make_input(int left, int right, int up, int down, int flap_edge, int dash_edge)
{
    return game_make_input_for(0, left, right, up, down, flap_edge, dash_edge);
}

int game_chain_dy(const Solid *c)
{
    if (!c->hit_on || c->y > 0) return 0;
    float u = (g_clock - c->hit_t0) / 0.32f;
    if (u < 0 || u >= 1) return 0;
    return (int)jsround(c->hit_amp * sinf(3.14159265f * u));
}

int game_chain_dx(const Solid *c)
{
    if (!c->hit_on || c->y <= 0) return 0;
    const double u = ((double)g_clock - (double)c->hit_t0) / 0.7;
    if (u < 0 || u >= 1) return 0;
    return (int)jsround((double)c->hit_amp * c->hit_dir * sin(2 * 3.14159265358979323846 * u) * (1 - u));
}

/* Onda de uma batida na corrente: x0 = centro da fonte, mx = centro do ratinho (o balanço vai para o lado oposto). Elos do teto a menos
   de 48 px sobem e descem com atraso crescente; as correntes penduradas ligadas a eles balançam (a onda desce pela coluna) e, se a
   batida foi numa pendurada, a onda sai do elo batido. Igual a chainWave do jogo web. */
void game_chain_wave(const Solid *src, float x0, float mx)
{
    for (int s = 0; s < g_nsolids; s++) {
        Solid *c = &g_solids[s];
        if (c->t != T_CHAIN) continue;
        const float dist = fabsf(c->x + 4 - x0);
        if (dist >= 48) continue;
        const float base = dist < 12 ? 2.0f : dist < 28 ? 1.6f : 1.0f;
        if (c->y <= 0) { c->hit_on = 1; c->hit_t0 = g_clock + dist * 0.003f; c->hit_amp = base; continue; }
        int i = 0, n = 0;                                     /* posição na coluna (0 = a de cima) e tamanho da coluna */
        for (int q = 0; q < g_nsolids; q++) {
            const Solid *o = &g_solids[q];
            if (o->t != T_CHAIN || o->y <= 0 || o->x != c->x) continue;
            n++;
            if (o->y < c->y) i++;
        }
        int si = 0;                                           /* posição do elo batido na coluna */
        if (src->y > 0) for (int q = 0; q < g_nsolids; q++) {
            const Solid *o = &g_solids[q];
            if (o->t == T_CHAIN && o->y > 0 && o->x == src->x && o->y < src->y) si++;
        }
        const int steps = (src->y > 0 && src->x == c->x) ? abs(i - si) : i;    /* a onda sai do elo batido (nos dois sentidos) */
        c->hit_on = 1;
        c->hit_t0 = g_clock + dist * 0.003f + steps * 0.02f;
        c->hit_amp = base * 1.5f * (0.4f + 0.6f * (float)(i + 1) / (float)n);
        c->hit_dir = mx < c->x + 4 ? 1 : -1;
    }
}

/* ---------- física (stepMouse) ---------- */
typedef struct { int si, ri; } Pend;
#define MAX_PEND 192

#define STUN_TIME 0.10f
static const Input NO_INPUT = { 0, 0, 0, 0, 0 };
static void step_mouse(Mouse *m, const Input *inp, float dt)
{
    if (m->chainHeat > 0) m->chainHeat = fmaxf(0, m->chainHeat - dt * P_CHAIN_COOL);
    if (m->state == S_OUT) return;
    if (m->state == S_GONE || m->state == S_DOWN) { m->downT -= dt; if (m->downT <= 0) respawn(m); return; }
    if (m->state == S_PLUNGE) {
        m->vy = fminf(m->vy + P_GRAVITY * dt, 50);
        m->y += m->vy * dt;
        const float pcx = m->x + 4;
        if (m->y + ANCH + 10 >= 216 && !m->plopped) {            /* tocou a lava: respingo */
            m->plopped = 1; m->sinkT = 0;
            sfx(SFX_PLOP, 0);
            for (int i = 0; i < 10; i++) {
                const float a = -3.14159265f / 2 + (game_rndf() - 0.5f) * 1.6f, sp = 35 + game_rndf() * 45;
                static const int LAVA_C[3] = { 8, 9, 10 };
                fx_add(pcx + (game_rndf() - 0.5f) * 6, 215, cosf(a) * sp * 0.6f, sinf(a) * sp, 260, 0.55f, LAVA_C[i % 3], 1);
            }
        }
        if (m->plopped && m->y < SCR_H) {                         /* afundando: bolhas e fagulhas subindo */
            m->sinkT -= dt;
            if (m->sinkT <= 0) {
                m->sinkT = 0.07f;
                fx_add(pcx + (game_rndf() - 0.5f) * 10, 216 + game_rndf() * 3, (game_rndf() - 0.5f) * 14, -(14 + game_rndf() * 22), 90, 0.45f,
                       game_rndf() < 0.5f ? 10 : 9, game_rndf() < 0.3f ? 2 : 1);
            }
        }
        if (m->y > SCR_H + 4) { m->state = S_GONE; m->downT = 1.0f; }
        return;
    }

    if (m->blink > 0) m->blink -= dt;
    if (m->stabCd > 0) m->stabCd -= dt;
    if (m->dashCd > 0) m->dashCd -= dt;
    if (m->dashUsed && m->dashCd <= 0 && m->dashT <= 0 && m->grounded && m->state == S_ALIVE) recharge_dash(m);
    if (m->dashUsed && m->state == S_ALIVE && (m->dashReload -= dt) <= 0) recharge_dash(m);
    if (m->bumpCd > 0) m->bumpCd -= dt;
    if (m->stun > 0) { m->stun -= dt; inp = &NO_INPUT; }      /* atordoado: ignora os controles (a física continua) */
    if (m->state != S_ALIVE) { end_dash(m); m->dashUsed = 0; }

    const int alive = m->state == S_ALIVE;
    const int nb = alive ? (m->balloons[0] ? 1 : 0) + (m->balloons[1] ? 1 : 0) : 0;
    m->cen = approachf(m->cen, nb == 1 ? 1.0f : 0.0f, 7 * dt);
    const int dir = alive ? inp->dir : 0;

    if (alive && inp->dashY && !m->dashUsed && m->dashCd <= 0 && m->dashT <= 0) {
        m->dashT = DASH_TIME_V; m->dashCd = DASH_CD; m->dashUsed = 1; m->dashReload = DASH_RELOAD;
        m->dashV = 1; m->dashU = 0; m->dashDir = m->facing;
        fx_puff(m->x + 4, m->y - 1, 4, 4, 0);
        if (m->ctl >= 0) sfx(SFX_DASH, 0);
    }
    if (alive && inp->dashU && !m->dashUsed && m->dashCd <= 0 && m->dashT <= 0) {
        m->dashT = DASH_TIME_U; m->dashCd = DASH_CD; m->dashUsed = 1; m->dashReload = DASH_RELOAD;
        m->dashV = 0; m->dashU = 1; m->dashDir = m->facing;
        fx_puff(m->x + 4, m->y + 8, 4, 4, 1);
        if (m->ctl >= 0) sfx(SFX_DASH, 0);
    }
    if (alive && inp->dash && !m->dashUsed && m->dashCd <= 0 && m->dashT <= 0) {
        m->dashT = DASH_TIME; m->dashCd = DASH_CD; m->dashUsed = 1; m->dashReload = DASH_RELOAD;
        m->dashV = 0; m->dashU = 0; m->dashDir = inp->dash; m->facing = inp->dash;
        fx_puff(m->x + 4 - inp->dash * 3, m->y + 6, 4, 4, 0);
        if (m->ctl >= 0) sfx(SFX_DASH, 0);
    }
    if (dir) m->facing = dir;
    if (m->flapCd > 0) m->flapCd -= dt;
    if (alive && inp->flap && m->flapCd <= 0) do_flap(m, dir, nb);
    if (m->flapT > 0) m->flapT = fmaxf(0, m->flapT - dt);

    if (m->grounded) {
        if (dir) m->vx += dir * GROUND_ACCEL * dt; else m->vx = approachf(m->vx, 0, GROUND_FRICTION * dt);
        if (fabsf(m->vx) > WALK_SPEED) m->vx = approachf(m->vx, sgnf(m->vx) * WALK_SPEED, GROUND_FRICTION * dt);
    } else {
        const float lim = P_MAX_AIR;
        if (fabsf(m->vx) > lim) {                         /* inércia do dash vai sumindo aos poucos */
            if (dir && sgnf(m->vx) != dir) m->vx += dir * P_AIR_ACCEL * dt;
            if (fabsf(m->vx) > lim) m->vx = approachf(m->vx, sgnf(m->vx) * lim, INERTIA_DECAY * dt);
        } else {
            if (dir) m->vx += dir * P_AIR_ACCEL * dt; else m->vx = approachf(m->vx, 0, P_AIR_DRAG * dt);
            m->vx = clampf(m->vx, -lim, lim);
        }
    }
    const float gmul = nb == 2 ? 1.0f : nb == 1 ? 1.45f : 1.75f;
    m->vy = clampf(m->vy + P_GRAVITY * gmul * dt, -MAX_RISE, nb == 0 ? 300.0f : 143.0f);
    if (m->dashT > 0) {
        m->dashT -= dt;
        if (m->dashV) { m->vy = DASH_SPEED; m->vx *= 0.9f; }
        else if (m->dashU) { m->vy = -DASH_SPEED; m->vx *= 0.9f; }
        else { m->vx = m->dashDir * DASH_SPEED * cosf(DASH_ANG); m->vy = DASH_SPEED * sinf(DASH_ANG); }
        if (game_rndf() < 0.7f) fx_add(m->x + 4 - m->dashDir * 3, m->y + 2 + game_rndf() * 5, 0, 0, 0, 0.18f, 7, 1);   /* rastro */
        if (m->dashT <= 0) {
            if (m->dashV) m->vy = fminf(m->vy, 60);
            else if (m->dashU) m->vy = fmaxf(m->vy, -60);
            else { m->vx = m->dashDir * fminf(fabsf(m->vx), 130); m->vy = fminf(m->vy, 30); }
            m->dashV = 0; m->dashU = 0;
        }
    }

    Rect rects[3];
    const int nr = game_rects(m, 1, rects);
    Pend pend[MAX_PEND];
    int npend = 0;

    /* eixo X */
    const float dirX = sgnf(m->vx);
    const float px0 = m->x;
    m->x += m->vx * dt;
    Solid *hitX = NULL;
    int bodyWall = 0;
    if (dirX != 0) {
        for (int i = 0; i < g_nsolids; i++) {
            Solid *sd = &g_solids[i];
            for (int k = 0; k < nr; k++) {
                const Rect *r = &rects[k];
                if (r->kind == R_BAL && !m->balloons[r->i]) continue;
                if (!overlaps(m, r, sd, 0)) continue;
                const float pl = px0 + r->ox;             /* só resolve de lado se estava fora da plataforma antes */
                if (dirX > 0 ? pl + r->w > sd->x + 0.01f : pl < sd->x + sd->w - 0.01f) {
                    if (npend < MAX_PEND) { pend[npend].si = i; pend[npend].ri = k; npend++; }
                    continue;
                }
                m->x = dirX > 0 ? sd->x - (r->ox + r->w) : sd->x + sd->w - r->ox;
                if (r->kind == R_BODY && !(sd->t == T_CHAIN && sd->y > 0)) bodyWall = 1;   /* corrente (como a do teto) não recarrega o dash */
                if (!hitX || sd->t == T_RUBBER || sd->lock) hitX = sd;                    /* o bloco da ponta tem prioridade (atordoa) */
            }
        }
    }
    if (hitX) {
        if (hitX->t == T_RUBBER) {
            m->vx = -dirX * fmaxf(fabsf(m->vx), 52); hitX->flash = 0.12f; sfx(SFX_BOING, 0); end_dash(m); recharge_dash(m);
        } else if (hitX->t == T_CHAIN && hitX->y > 0) {   /* corrente pendurada: a mesma batida da do teto, girada 90° */
            m->chainHeat = fminf(25, m->chainHeat + 1);
            const float heatMul = powf(2.0f, (m->chainHeat - 1) / 10.0f);
            m->vx = -dirX * fminf(420, fmaxf(fabsf(m->vx) * 0.8f, 45) * P_CHAIN_SLAP * heatMul);
            end_dash(m);
            m->vy += (rndf() < 0.5f ? -14.0f : 14.0f);
            game_chain_wave(hitX, hitX->x + 4, m->x + 4);
            if (hitX->lock) m->stun = STUN_TIME;
            if (m->ctl >= 0) sfx(SFX_CHAIN, 0);
        } else m->vx = m->grounded ? 0 : -m->vx * 0.35f;
    }

    /* eixo Y */
    const float vyb = m->vy;
    const int wasGrounded = m->grounded;
    Solid *landed = NULL, *bonked = NULL;
    int balBrick = 0;
    const float py0 = m->y;
    m->y += m->vy * dt;
    m->grounded = 0;
    for (int i = 0; i < g_nsolids; i++) {
        Solid *sd = &g_solids[i];
        for (int k = 0; k < nr; k++) {
            const Rect *r = &rects[k];
            if (r->kind == R_BAL && !m->balloons[r->i]) continue;
            if (!overlaps(m, r, sd, 0)) continue;
            if (vyb > 0) {
                if (r->kind != R_BODY) continue;
                if (py0 + r->oy + r->h > sd->y + 0.01f) {
                    if (npend < MAX_PEND) { pend[npend].si = i; pend[npend].ri = k; npend++; }
                    continue;
                }
                m->y = sd->y - (r->oy + r->h);
                if (!landed || sd->t == T_RUBBER) landed = sd;
            } else if (vyb < 0) {
                if (py0 + r->oy < sd->y + sd->h - 0.01f) {
                    if (npend < MAX_PEND) { pend[npend].si = i; pend[npend].ri = k; npend++; }
                    continue;
                }
                m->y = sd->y + sd->h - r->oy;
                if (r->kind == R_BODY && sd->t != T_CHAIN) bodyWall = 1;
                if (r->kind == R_BAL && sd->t == T_BRICK) balBrick = 1;
                if (!bonked || sd->t == T_RUBBER || sd->lock) bonked = sd;
            }
        }
    }
    for (int p = 0; p < npend; p++) {                      /* raspões: empurra pelo caminho mais curto */
        const Solid *sd = &g_solids[pend[p].si];
        const Rect *r = &rects[pend[p].ri];
        if (!overlaps(m, r, sd, 0)) continue;
        const float dl = m->x + r->ox + r->w - sd->x, dr = sd->x + sd->w - (m->x + r->ox);
        const float du = m->y + r->oy + r->h - sd->y, dd = sd->y + sd->h - (m->y + r->oy);
        const float mn = fminf(fminf(dl, dr), fminf(du, dd));
        if (mn == du) { m->y -= du; if (r->kind == R_BODY && m->vy > 0) { m->vy = 0; m->grounded = 1; m->landType = sd->t; } }
        else if (mn == dd) { m->y += dd; if (m->vy < 0) m->vy = 0; }
        else if (mn == dl) { m->x -= dl; if (m->vx > 0) m->vx = 0; }
        else { m->x += dr; if (m->vx < 0) m->vx = 0; }
    }
    if (landed) {
        m->landType = landed->t;
        if (landed->t == T_RUBBER) {
            landed->flash = 0.12f; sfx(SFX_BOING, 0); end_dash(m); recharge_dash(m);
            if (alive) m->vy = -clampf(fmaxf(vyb * 0.95f, 100), 0, 175);
            else { m->vy = -vyb * 0.55f; if (-m->vy < 34) { m->vy = 0; m->grounded = 1; } }
        } else { m->vy = 0; m->grounded = 1; }
    }
    if (bonked) {
        if (bonked->t == T_RUBBER) {
            m->vy = fmaxf(fabsf(vyb) * 0.8f, 45); bonked->flash = 0.12f; sfx(SFX_BOING, 0); end_dash(m); recharge_dash(m);
        } else if (bonked->t == T_CHAIN) {                 /* corrente: empurra para baixo, força cresce com batidas seguidas */
            m->chainHeat = fminf(25, m->chainHeat + 1);
            const float heatMul = powf(2.0f, (m->chainHeat - 1) / 10.0f);
            m->vy = fminf(420, fmaxf(fabsf(vyb) * 0.8f, 45) * P_CHAIN_SLAP * heatMul);
            end_dash(m);
            m->vx += (rndf() < 0.5f ? -14.0f : 14.0f);
            game_chain_wave(bonked, bonked->y > 0 ? bonked->x + 4 : m->x + 4, m->x + 4);
            if (bonked->lock) m->stun = STUN_TIME;
            if (m->ctl >= 0) sfx(SFX_CHAIN, 0);
        } else if (balBrick) { m->vy = fmaxf(fabsf(vyb) * 0.8f, 45) * 0.5f; sfx(SFX_BONK, 0); }
        else { m->vy = -vyb * 0.35f; sfx(SFX_BONK, 0); }
    }
    if (bodyWall && m->dashCd <= 0) recharge_dash(m);
    if (m->grounded && !wasGrounded && vyb > 52 && alive) {          /* poeira do pouso */
        fx_puff(m->x + 4, m->y + 7, 3, 8, 0);
        if (m->ctl >= 0) sfx(SFX_LAND, 0);
    }

    if (m->x + 4 < 0) m->x += SCR_W; else if (m->x + 4 >= SCR_W) m->x -= SCR_W;   /* wrap-around */

    /* espinhos estouram balões */
    if (alive && m->blink <= 0) {
        Rect rs[3];
        const int n = game_rects(m, 0, rs);
        int popped = 0;
        for (int k = 0; k < n && !popped; k++) {
            if (rs[k].kind != R_BAL) continue;
            for (int i = 0; i < g_nsolids; i++) {
                if (g_solids[i].t != T_SPIKE) continue;
                if (overlaps(m, &rs[k], &g_solids[i], 1)) { pop_balloon(m, rs[k].i); popped = 1; break; }
            }
        }
    }

    m->ba_pl = m->ba_cl; m->ba_pd = m->ba_cd;                /* balão 2 segue o balão 1 com 1 passo de atraso */
    m->ba_cl = (int)clampf(jsround(-m->vx / 28), -2, 2);
    m->ba_cd = (int)clampf(jsround(-m->vy / 70), -1, 1);

    /* lava */
    if (alive || m->state == S_FALLING) {
        for (int i = 0; i < g_npits; i++) if (overlaps(m, &rects[0], &g_pits[i], 0)) {
            for (int b = 0; b < 2; b++) if (m->balloons[b]) fx_burst(m->x + balx(m, b) + BAL_W / 2.0f, m->y + ANCH - ROPE - BAL_H + BAL_BH / 2.0f, m->bc);
            on_death(m);
            if (m->balloons[0] || m->balloons[1]) sfx(SFX_POP, 0);        /* sem balões não há o que estourar */
            sfx(SFX_PLUNGE_FALL, 0);
            m->balloons[0] = m->balloons[1] = 0;
            m->state = S_PLUNGE; m->plopped = 0; m->vx = 0; m->grounded = 0; m->blink = 0; m->flapT = 0;
            return;
        }
    }
    if (m->state == S_FALLING && m->grounded) {            /* caiu sem balões: bate no chão */
        on_death(m);
        m->state = S_DOWN; m->downT = 1.6f; m->vx = 0; m->vy = 0;
        m->balloons[0] = m->balloons[1] = 0;
        g_shake = 0.25f;
        sfx(m->landType == T_RUBBER ? SFX_SLAP_SOFT : SFX_SLAP, 0);
        fx_puff(m->x + 4, m->y + 7, 8, 12, 0);
        fx_spawn_debris(m->x, m->y, m->facing, m->look);
    }
    if (m->grounded && fabsf(m->vx) > 6) m->walkT += dt; else m->walkT = 0;
}

/* ---------- IA dos bots (aiTarget / aiInput do jogo web) ---------- */
static Mouse *ai_target(const Mouse *m)
{
    Mouse *best = NULL;
    float bd = 1e9f;
    for (int pass = 0; pass < 2 && !best; pass++)        /* humano vivo mais próximo; sem humanos, qualquer um */
        for (int i = 0; i < game_nactive(); i++) {
            Mouse *o = &g_mice[i];
            if (o == m || o->state != S_ALIVE || (pass == 0 && o->ctl < 0)) continue;
            const float d = fabsf(o->x - m->x) + fabsf(o->y - m->y);
            if (d < bd) { bd = d; best = o; }
        }
    return best;
}

static Input ai_input(Mouse *m, float dt)
{
    m->aiT -= dt;
    if (m->aiT <= 0) {
        m->aiT = 1 + rndf() * 2;
        m->aiDir = (int)floorf(rndf() * 3) - 1;
        m->aiTgt = 105 + rndf() * 35;
        m->aiChase = rndf() < 0.6f;                      /* às vezes persegue o jogador */
    }
    const Mouse *tg = ai_target(m);
    if (m->aiChase && tg) {
        const float dx = tg->x - m->x;
        m->aiDir = fabsf(dx) < 4 ? 0 : (int)sgnf(dx);
        m->aiTgt = clampf(tg->y - 2, 40, 175);           /* agulha na altura dos balões do alvo */
    }
    Input out;
    memset(&out, 0, sizeof out);
    out.dir = m->aiDir;
    out.flap = m->y + 8 > m->aiTgt && m->vy > -14;
    if (m->state == S_ALIVE && !m->dashUsed && m->dashCd <= 0 && m->dashT <= 0) {   /* bots também dão dash */
        const float r = rndf();
        if (m->aiChase && tg) {
            const float dx = tg->x - m->x, dy = tg->y - m->y;
            if (fabsf(dy) < 22 && fabsf(dx) > 14 && fabsf(dx) < 70 && r < 0.05f) out.dash = (int)sgnf(dx);
            else if (dy > 26 && fabsf(dx) < 12 && r < 0.04f) out.dashY = 1;
        } else if (r < 0.004f && m->aiDir) out.dash = m->aiDir;
    }
    return out;
}

/* ---------- ratinhos se esbarram ---------- */
static void body_bounce(void)
{
    const int n = game_nactive();
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) {
        Mouse *a = &g_mice[i], *b = &g_mice[j];
        if (a->state != S_ALIVE || b->state != S_ALIVE) continue;
        Rect ra[3], rb[3];
        game_rects(a, 0, ra); game_rects(b, 0, rb);
        const float ax = a->x + ra[0].ox, ay = a->y + ra[0].oy, bx = b->x + rb[0].ox, by = b->y + rb[0].oy;
        const float ox = fminf(ax + ra[0].w, bx + rb[0].w) - fmaxf(ax, bx);
        const float oy = fminf(ay + ra[0].h, by + rb[0].h) - fmaxf(ay, by);
        if (ox <= 0 || oy <= 0) continue;
        if (ox <= oy) {
            const float sd = ax + ra[0].w / 2 < bx + rb[0].w / 2 ? -1.0f : 1.0f;     /* a vai para o lado sd */
            a->x += sd * ox / 2; b->x -= sd * ox / 2;
            a->vx = sd * fmaxf(fabsf(a->vx) * 0.5f, 50); b->vx = -sd * fmaxf(fabsf(b->vx) * 0.5f, 50);
        } else {
            const float sd = ay + ra[0].h / 2 < by + rb[0].h / 2 ? -1.0f : 1.0f;     /* -1: a está em cima */
            a->y += sd * oy / 2; b->y -= sd * oy / 2;
            a->vy = sd * 70; b->vy = -sd * 70;
        }
        end_dash(a); end_dash(b);
        if (a->bumpCd <= 0 && b->bumpCd <= 0) {
            a->bumpCd = b->bumpCd = 0.15f;
            fx_puff((ax + bx) / 2 + 3, (ay + by) / 2 + 3, 3, 4, 0);
            if (a->ctl >= 0 || b->ctl >= 0) sfx(SFX_BOING, 0);
        }
    }
}

/* ---------- combate: pés e agulha estouram balões ---------- */
#define ATK_OX 3
#define ATK_OY 6
#define ATK_W 11
#define ATK_H 2

static void combat(void)
{
    const int n = game_nactive();
    for (int a = 0; a < n; a++) {
        Mouse *at = &g_mice[a];
        if (at->state != S_ALIVE || at->stabCd > 0) continue;
        const float fx0 = at->facing > 0 ? at->x + ATK_OX : at->x + 8 - (ATK_OX + ATK_W), fy0 = at->y + ATK_OY;
        int done = 0;
        for (int b = 0; b < n && !done; b++) {
            Mouse *tg = &g_mice[b];
            if (tg == at || tg->state != S_ALIVE || tg->blink > 0) continue;
            Rect rs[3];
            const int nr = game_rects(tg, 0, rs);
            for (int k = 0; k < nr && !done; k++) {
                const Rect *r = &rs[k];
                if (r->kind != R_BAL) continue;
                const float bx = tg->x + r->ox, by = tg->y + r->oy;
                if (fx0 < bx + r->w && fx0 + ATK_W > bx && fy0 < by + r->h && fy0 + ATK_H > by) {
                    pop_balloon(tg, r->i);
                    tg->lastAtk = a; tg->lastAtkT = g_simT;
                    tg->vx += at->facing * 60; tg->vy -= 22;
                    at->stabCd = 0.35f;
                    done = 1;
                }
            }
        }
    }
}

void game_step(const Input pads[GAME_MAX_PADS], float dt)
{
    if (g_phase != PH_PLAY) return;
    g_clock += dt;
    if (g_shake > 0) g_shake = fmaxf(0, g_shake - dt);
    const int n = game_nactive();
    for (int i = 0; i < n; i++) {
        Mouse *m = &g_mice[i];
        const Input in = (m->ctl >= 0 && m->ctl < GAME_MAX_PADS) ? pads[m->ctl] : ai_input(m, dt);
        step_mouse(m, &in, dt);
    }
    body_bounce();
    combat();
    g_simT += dt;
    for (int i = g_npopups - 1; i >= 0; i--) {
        g_popups[i].t += dt;
        if (g_popups[i].t > 1) { for (int k = i; k < g_npopups - 1; k++) g_popups[k] = g_popups[k + 1]; g_npopups--; }
    }
    if (g_opts.mode == MODE_TIME) {
        const int pc = (int)ceilf(g_matchT);
        g_matchT -= dt;
        if (g_matchT > 0 && g_matchT <= 10 && (int)ceilf(g_matchT) != pc) sfx(SFX_TICK, (int)ceilf(g_matchT) % 2);
        if (g_matchT <= 0) end_match();
    }
    else check_lives_end();
    for (int i = 0; i < g_nsolids; i++)
        if (g_solids[i].flash > 0) g_solids[i].flash = fmaxf(0, g_solids[i].flash - dt);
    fx_step(dt);
}

/* ---------- menu, pausa e fim de partida ---------- */
static int clampi(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }
static int highest_human(void)                       /* maior vaga com humano (0 se nenhum) */
{
    int r = 0;
    for (int i = 0; i < GAME_MAX_MICE; i++) if (g_mice[i].ctl >= 0) r = i;
    return r;
}
static int idx_of(const int *tab, int v) { for (int i = 0; i < 4; i++) if (tab[i] == v) return i; return 0; }

static void set_bots(int n)
{
    const int hh = highest_human();
    g_opts.bots = n < hh ? hh : n;
    reset_all();
}

void game_to_title(void) { g_phase = PH_TITLE; g_menu_row = 0; reset_all(); }

void game_start(int pad)
{
    if (!humans_count()) g_mice[0].ctl = pad >= 0 ? pad : 0;    /* só bots: quem apertou Start vira o ratinho 1 */
    reset_all();
    g_phase = PH_PLAY;
}

void game_handle_start(int pad)
{
    if (g_phase == PH_TITLE) game_start(pad);
    else if (g_phase == PH_PLAY) { g_phase = PH_PAUSED; sfx(SFX_PAUSE, 0); }
    else if (g_phase == PH_PAUSED) { g_phase = PH_PLAY; sfx(SFX_RESUME, 0); }
    else if (g_phase == PH_OVER && g_overT > 0.6f) game_start(-1);
}

void game_idle(float dt) { g_clock += dt; if (g_phase == PH_OVER) g_overT += dt; }   /* relógio real: lava e letras animam também nas telas */

void game_menu_move(int d) { g_menu_row = clampi(g_menu_row + d, 0, 3); sfx(SFX_MENU_MOVE, 0); }

void game_menu_change(int d)
{
    if (g_menu_row == 0) {
        const int hs = highest_human() + 1;
        const int n = clampi(g_opts.bots + 1 + d, hs, 4);
        if (n - 1 != g_opts.bots) { set_bots(n - 1); sfx(SFX_MENU_PLAYERS, n); }
    } else if (g_menu_row == 1) {
        g_opts.mode = g_opts.mode == MODE_TIME ? MODE_LIVES : MODE_TIME;
        reset_all();
        sfx(SFX_MENU_MODE, 0);
    } else if (g_menu_row == 3) {
        const int i = clampi(g_opts.level + d, 0, GAME_NUM_LEVELS - 1);
        if (i != g_opts.level) { game_set_level(i); sfx(SFX_MENU_VALUE, i); }
    } else if (g_opts.mode == MODE_TIME) {
        const int i = clampi(idx_of(TIMES, g_opts.minutes) + d, 0, 3);
        if (TIMES[i] != g_opts.minutes) { g_opts.minutes = TIMES[i]; reset_all(); sfx(SFX_MENU_VALUE, i); }
    } else {
        const int i = clampi(idx_of(LIVES_OPT, g_opts.lives) + d, 0, 3);
        if (LIVES_OPT[i] != g_opts.lives) { g_opts.lives = LIVES_OPT[i]; reset_all(); sfx(SFX_MENU_VALUE, i); }
    }
}

int game_pad_slot(int pad)
{
    for (int i = 0; i < GAME_MAX_MICE; i++) if (g_mice[i].ctl == pad) return i;
    return -1;
}

void game_toggle_join(int pad)                       /* Select na tela inicial: entra no jogo (próxima vaga livre) ou sai */
{
    const int cur = game_pad_slot(pad);
    if (cur >= 0) { g_mice[cur].ctl = -1; sfx(SFX_LEAVE, 0); return; }
    int slot = -1;
    for (int i = 0; i < GAME_MAX_MICE && slot < 0; i++) if (g_mice[i].ctl < 0) slot = i;
    if (slot < 0) return;
    g_mice[slot].ctl = pad;
    if (slot > g_opts.bots) set_bots(slot);
    sfx(SFX_JOIN, 0);
}
