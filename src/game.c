/* Ratmosphere - lógica do jogo. Veja game.h. */
#include "game.h"
#include "effects.h"
#include <math.h>
#include <string.h>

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
Mouse g_mouse;
float g_clock;
float g_shake;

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
    Solid *s = &g_solids[g_nsolids++];
    memset(s, 0, sizeof *s);
    s->x = x; s->y = y; s->w = w; s->h = h; s->t = t;
}

typedef struct { float x, y; } Spawn;
static Spawn spawns[8];
static int nspawns, spawn_hist[2] = { -1, -1 };

static void build_level(void)
{
    g_nsolids = 0;
    add(-32, -24, 320, 24, T_WALL);
    add(-32, 208, 80, 16, T_BRICK);
    add(72, 208, 40, 16, T_BRICK);
    add(144, 208, 40, 16, T_BRICK);
    add(208, 208, 80, 16, T_BRICK);
    add(38, 160, 28, 8, T_BRICK);
    add(190, 160, 28, 8, T_BRICK);
    add(112, 112, 32, 8, T_BRICK);
    add(26, 72, 20, 8, T_BRICK);
    add(210, 72, 20, 8, T_BRICK);
    for (int i = 0; i < 4; i++) add(112 + 8 * i, 208, 8, 8, T_RUBBER);
    for (int i = 0; i < 4; i++) add(112 + 8 * i, 216, 8, 8, T_RUBBER);
    add(60, 128, 8, 8, T_RUBBER);
    add(68, 128, 8, 8, T_RUBBER);
    add(180, 128, 8, 8, T_RUBBER);
    add(188, 128, 8, 8, T_RUBBER);
    add(64, 20, 8, 8, T_SPIKE);
    add(188, 20, 8, 8, T_SPIKE);
    for (int x = 0; x < SCR_W; x += 8) add((float)x, 0, 8, 8, T_CHAIN);

    memset(g_pits, 0, sizeof g_pits);
    g_pits[0].x = 48;  g_pits[0].y = 214; g_pits[0].w = 24; g_pits[0].h = 40;
    g_pits[1].x = 184; g_pits[1].y = 214; g_pits[1].w = 24; g_pits[1].h = 40;

    nspawns = 0;
    for (int i = 0; i < g_nsolids; i++)
        if (g_solids[i].t == T_BRICK && g_solids[i].y < 200 && nspawns < 8) {
            spawns[nspawns].x = g_solids[i].x + g_solids[i].w / 2 - 4;
            spawns[nspawns].y = g_solids[i].y - 8;
            nspawns++;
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
void game_respawn(void)
{
    Mouse *m = &g_mouse;
    int ok[8], nok = 0;
    for (int i = 0; i < nspawns; i++)
        if (!(spawn_hist[0] == i && spawn_hist[1] == i)) ok[nok++] = i;   /* no máx. 2x seguidas no mesmo ponto */
    int pick = ok[(int)(rndf() * nok) % nok];
    spawn_hist[1] = spawn_hist[0]; spawn_hist[0] = pick;

    memset(m, 0, sizeof *m);
    m->x = spawns[pick].x; m->y = spawns[pick].y;
    m->facing = m->x < SCR_W / 2 - 4 ? 1 : -1;
    m->state = S_ALIVE;
    m->balloons[0] = m->balloons[1] = 1;
    m->blink = 1.2f;
    m->bc = 8;
}

void game_init(unsigned seed)
{
    if (seed) rng_state = seed;
    g_clock = 0;
    g_shake = 0;
    fx_clear();
    spawn_hist[0] = spawn_hist[1] = -1;
    build_level();
    game_respawn();
}

static void pop_balloon(Mouse *m, int i)
{
    if (m->state != S_ALIVE || !m->balloons[i]) return;
    m->balloons[i] = 0;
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
}

static void do_flap(Mouse *m, int dir, int nb)
{
    m->vy = clampf((m->vy > 0 ? m->vy * 0.25f : m->vy) - P_FLAP * (nb == 1 ? 0.9f : 1.0f), -MAX_RISE, 300);
    if (dir) m->vx = clampf(m->vx + dir * FLAP_PUSH, -P_MAX_AIR, P_MAX_AIR);
    m->grounded = 0;
    m->flapT = FLAP_ANIM;
    m->flapCd = FLAP_CD;
    fx_puff(m->x + 3, m->y + 7, 2, 8, 1);
}

Input game_make_input(int left, int right, int up, int down, int flap_edge, int dash_edge)
{
    Input in;
    memset(&in, 0, sizeof in);
    in.dir = (right ? 1 : 0) - (left ? 1 : 0);
    in.flap = flap_edge;
    if (dash_edge) {
        if (down) in.dashY = 1;
        else if (up) in.dashU = 1;
        else in.dash = in.dir ? in.dir : g_mouse.facing;
    }
    return in;
}

int game_chain_dy(const Solid *c)
{
    if (!c->hit_on) return 0;
    float u = (g_clock - c->hit_t0) / 0.32f;
    if (u < 0 || u >= 1) return 0;
    return (int)jsround(c->hit_amp * sinf(3.14159265f * u));
}

/* ---------- física (stepMouse) ---------- */
typedef struct { int si, ri; } Pend;
#define MAX_PEND 192

static void step_mouse(Mouse *m, const Input *inp, float dt)
{
    if (m->chainHeat > 0) m->chainHeat = fmaxf(0, m->chainHeat - dt * P_CHAIN_COOL);
    if (m->state == S_GONE || m->state == S_DOWN) { m->downT -= dt; if (m->downT <= 0) game_respawn(); return; }
    if (m->state == S_PLUNGE) {
        m->vy = fminf(m->vy + P_GRAVITY * dt, 50);
        m->y += m->vy * dt;
        const float pcx = m->x + 4;
        if (m->y + ANCH + 10 >= 216 && !m->plopped) {            /* tocou a lava: respingo */
            m->plopped = 1; m->sinkT = 0;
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
    if (m->dashCd > 0) m->dashCd -= dt;
    if (m->dashUsed && m->dashCd <= 0 && m->dashT <= 0 && m->grounded && m->state == S_ALIVE) recharge_dash(m);
    if (m->dashUsed && m->state == S_ALIVE && (m->dashReload -= dt) <= 0) recharge_dash(m);
    if (m->state != S_ALIVE) { end_dash(m); m->dashUsed = 0; }

    const int alive = m->state == S_ALIVE;
    const int nb = alive ? (m->balloons[0] ? 1 : 0) + (m->balloons[1] ? 1 : 0) : 0;
    m->cen = approachf(m->cen, nb == 1 ? 1.0f : 0.0f, 7 * dt);
    const int dir = alive ? inp->dir : 0;

    if (alive && inp->dashY && !m->dashUsed && m->dashCd <= 0 && m->dashT <= 0) {
        m->dashT = DASH_TIME_V; m->dashCd = DASH_CD; m->dashUsed = 1; m->dashReload = DASH_RELOAD;
        m->dashV = 1; m->dashU = 0; m->dashDir = m->facing;
        fx_puff(m->x + 4, m->y - 1, 4, 4, 0);
    }
    if (alive && inp->dashU && !m->dashUsed && m->dashCd <= 0 && m->dashT <= 0) {
        m->dashT = DASH_TIME_U; m->dashCd = DASH_CD; m->dashUsed = 1; m->dashReload = DASH_RELOAD;
        m->dashV = 0; m->dashU = 1; m->dashDir = m->facing;
        fx_puff(m->x + 4, m->y + 8, 4, 4, 1);
    }
    if (alive && inp->dash && !m->dashUsed && m->dashCd <= 0 && m->dashT <= 0) {
        m->dashT = DASH_TIME; m->dashCd = DASH_CD; m->dashUsed = 1; m->dashReload = DASH_RELOAD;
        m->dashV = 0; m->dashU = 0; m->dashDir = inp->dash; m->facing = inp->dash;
        fx_puff(m->x + 4 - inp->dash * 3, m->y + 6, 4, 4, 0);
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
                if (r->kind == R_BODY) bodyWall = 1;
                if (!hitX || sd->t == T_RUBBER) hitX = sd;
            }
        }
    }
    if (hitX) {
        if (hitX->t == T_RUBBER) {
            m->vx = -dirX * fmaxf(fabsf(m->vx), 52); hitX->flash = 0.12f; end_dash(m); recharge_dash(m);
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
                if (!bonked || sd->t == T_RUBBER) bonked = sd;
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
        if (mn == du) { m->y -= du; if (r->kind == R_BODY && m->vy > 0) { m->vy = 0; m->grounded = 1; } }
        else if (mn == dd) { m->y += dd; if (m->vy < 0) m->vy = 0; }
        else if (mn == dl) { m->x -= dl; if (m->vx > 0) m->vx = 0; }
        else { m->x += dr; if (m->vx < 0) m->vx = 0; }
    }
    if (landed) {
        if (landed->t == T_RUBBER) {
            landed->flash = 0.12f; end_dash(m); recharge_dash(m);
            if (alive) m->vy = -clampf(fmaxf(vyb * 0.95f, 100), 0, 175);
            else { m->vy = -vyb * 0.55f; if (-m->vy < 34) { m->vy = 0; m->grounded = 1; } }
        } else { m->vy = 0; m->grounded = 1; }
    }
    if (bonked) {
        if (bonked->t == T_RUBBER) {
            m->vy = fmaxf(fabsf(vyb) * 0.8f, 45); bonked->flash = 0.12f; end_dash(m); recharge_dash(m);
        } else if (bonked->t == T_CHAIN) {                 /* corrente: empurra para baixo, força cresce com batidas seguidas */
            m->chainHeat = fminf(25, m->chainHeat + 1);
            const float heatMul = powf(2.0f, (m->chainHeat - 1) / 10.0f);
            m->vy = fminf(420, fmaxf(fabsf(vyb) * 0.8f, 45) * P_CHAIN_SLAP * heatMul);
            end_dash(m);
            m->vx += (rndf() < 0.5f ? -14.0f : 14.0f);
            for (int i = 0; i < g_nsolids; i++) {
                Solid *c = &g_solids[i];
                if (c->t != T_CHAIN) continue;
                const float dist = fabsf(c->x + 4 - (m->x + 4));
                if (dist < 48) { c->hit_on = 1; c->hit_t0 = g_clock + dist * 0.003f; c->hit_amp = dist < 12 ? 2.0f : dist < 28 ? 1.6f : 1.0f; }
            }
        } else if (balBrick) m->vy = fmaxf(fabsf(vyb) * 0.8f, 45) * 0.5f;
        else m->vy = -vyb * 0.35f;
    }
    if (bodyWall && m->dashCd <= 0) recharge_dash(m);
    if (m->grounded && !wasGrounded && vyb > 52 && alive) fx_puff(m->x + 4, m->y + 7, 3, 8, 0);   /* poeira do pouso */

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
        for (int i = 0; i < 2; i++) if (overlaps(m, &rects[0], &g_pits[i], 0)) {
            for (int b = 0; b < 2; b++) if (m->balloons[b]) fx_burst(m->x + balx(m, b) + BAL_W / 2.0f, m->y + ANCH - ROPE - BAL_H + BAL_BH / 2.0f, m->bc);
            m->balloons[0] = m->balloons[1] = 0;
            m->state = S_PLUNGE; m->plopped = 0; m->vx = 0; m->grounded = 0; m->blink = 0; m->flapT = 0;
            return;
        }
    }
    if (m->state == S_FALLING && m->grounded) {            /* caiu sem balões: bate no chão */
        m->state = S_DOWN; m->downT = 1.6f; m->vx = 0; m->vy = 0;
        m->balloons[0] = m->balloons[1] = 0;
        g_shake = 0.25f;
        fx_puff(m->x + 4, m->y + 7, 8, 12, 0);
        fx_spawn_debris(m->x, m->y, m->facing, 0);
    }
    if (m->grounded && fabsf(m->vx) > 6) m->walkT += dt; else m->walkT = 0;
}

void game_step(const Input *in, float dt)
{
    g_clock += dt;
    if (g_shake > 0) g_shake = fmaxf(0, g_shake - dt);
    step_mouse(&g_mouse, in, dt);
    for (int i = 0; i < g_nsolids; i++)
        if (g_solids[i].flash > 0) g_solids[i].flash = fmaxf(0, g_solids[i].flash - dt);
    fx_step(dt);
}
