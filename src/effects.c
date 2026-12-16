/* Ratmosphere - efeitos visuais. Veja effects.h. */
#include "effects.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI_F 3.14159265358979f

Fx g_fx[MAX_FX];
int g_nfx;
Debris g_debris[MAX_DEBRIS];
int g_ndebris;

static float rnd(void) { return game_rndf(); }

void fx_clear(void) { g_nfx = 0; g_ndebris = 0; }

void fx_add(float x, float y, float vx, float vy, float g, float life, int c, int sz)
{
    if (g_nfx >= MAX_FX) return;
    Fx *q = &g_fx[g_nfx++];
    q->x = x; q->y = y; q->vx = vx; q->vy = vy; q->g = g; q->life = life; q->max = life; q->c = c; q->sz = sz;
}

void fx_puff(float x, float y, int n, float spread, int down)
{
    for (int i = 0; i < n; i++)
        fx_add(x + (rnd() - 0.5f) * spread, y, (rnd() - 0.5f) * 20,
               down ? 8 + rnd() * 16 : -rnd() * 8, 0, 0.3f, 7, 1);
}

void fx_burst(float cx, float cy, int color)
{
    const int n = 8;                                           /* round(5 + 3 * tamanho do balão 1) */
    for (int i = 0; i < n; i++) {
        const float a = ((float)i / n) * PI_F * 2 + rnd() * 0.4f, sp = 30 + rnd() * 40;
        fx_add(cx, cy, cosf(a) * sp, sinf(a) * sp, 0, 0.4f, i % 4 == 3 ? 7 : color, 1);
    }
}

void fx_spawn_debris(float mx, float my, int facing, int look)
{
    if (g_ndebris + 2 > MAX_DEBRIS) g_ndebris = 0;
    const float f = (float)facing;
    Debris *n = &g_debris[g_ndebris++];
    n->kind = 0; n->f = facing; n->look = look; n->life = 2.2f; n->rot = 0;
    n->x = mx + 4 + f * 8; n->y = my + 6;
    n->vx = f * (28 + rnd() * 22); n->vy = -(95 + rnd() * 40); n->vr = f * (7 + rnd() * 4);
    Debris *w = &g_debris[g_ndebris++];
    w->kind = 1; w->f = facing; w->look = look; w->life = 2.2f; w->rot = 0;
    w->x = mx + 4 - f * 5; w->y = my + 7;
    w->vx = -f * (22 + rnd() * 26); w->vy = -(75 + rnd() * 40); w->vr = -f * (5 + rnd() * 4);
}

void fx_step(float dt)
{
    for (int i = 0; i < g_ndebris; ) {                          /* agulha e asa caem em arco e quicam nas plataformas */
        Debris *q = &g_debris[i];
        q->life -= dt; q->vy += GAME_GRAVITY * dt; q->x += q->vx * dt; q->y += q->vy * dt; q->rot += q->vr * dt;
        for (int k = 0; k < g_nsolids; k++) {
            const Solid *sd = &g_solids[k];
            if (sd->t == T_CHAIN || sd->t == T_WALL) continue;
            if (q->x > sd->x && q->x < sd->x + sd->w && q->y > sd->y && q->y < sd->y + 4 && q->vy > 0) {
                q->y = sd->y - 0.5f; q->vy *= -0.3f; q->vx *= 0.6f; q->vr *= 0.4f;
            }
        }
        if (q->life <= 0 || q->y > SCR_H + 10) { memmove(q, q + 1, (size_t)(g_ndebris - i - 1) * sizeof *q); g_ndebris--; }
        else i++;
    }
    int keep = 0;                                               /* partículas (preserva a ordem) */
    for (int i = 0; i < g_nfx; i++) {
        Fx *q = &g_fx[i];
        q->life -= dt; q->vy += q->g * dt; q->x += q->vx * dt; q->y += q->vy * dt;
        if (q->life > 0) g_fx[keep++] = *q;
    }
    g_nfx = keep;
}

void fx_draw(FillFn fn, void *ctx)
{
    for (int i = 0; i < g_nfx; i++) {
        const Fx *q = &g_fx[i];
        double a = (double)q->life / q->max * 1.5;
        if (a > 1) a = 1;
        fn(ctx, (int)floor((double)q->x + 0.5), (int)floor((double)q->y + 0.5), q->sz, q->sz, q->c, a);
    }
}

/* ---------- anel de recarga do dash: círculo de fora encolhendo, e faíscas no último quadro ---------- */
static void circle_px(FillFn fn, void *ctx, int cx, int cy, int rad, int pal)
{
    int x = rad, y = 0, e = 1 - rad;
    while (x >= y) {
        const int o[8][2] = { { x, y }, { y, x }, { -y, x }, { -x, y }, { -x, -y }, { -y, -x }, { y, -x }, { x, -y } };
        for (int i = 0; i < 8; i++) fn(ctx, cx + o[i][0], cy + o[i][1], 1, 1, pal, 1.0);
        y++;
        if (e < 0) e += 2 * y + 1; else { x--; e += 2 * (y - x) + 1; }
    }
}

static void line_pts(FillFn fn, void *ctx, int x0, int y0, int x1, int y1, int pal)
{
    const int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        fn(ctx, x0, y0, 1, 1, pal, 1.0);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void fx_ring_draw(FillFn fn, void *ctx, int cx, int cy, int frame, int pal_color)
{
    static const int RING_R[3] = { 9, 5, 2 };
    circle_px(fn, ctx, cx, cy, RING_R[frame], pal_color);
    if (frame == 2) {                                           /* faíscas lineares saindo do centro */
        for (int a = 0; a < 8; a++) {
            const double ang = a * 3.14159265358979 / 4 + 3.14159265358979 / 8, c = cos(ang), sn = sin(ang);
            line_pts(fn, ctx, (int)floor(cx + c * 5 + 0.5), (int)floor(cy + sn * 5 + 0.5),
                     (int)floor(cx + c * 10 + 0.5), (int)floor(cy + sn * 10 + 0.5), pal_color);
        }
    }
}

/* ---------- detritos: ctx.translate(round(x), round(y)); rotate(rot); scale(f, 1); drawImage(-floor(w/2), -floor(h/2)) ---------- */
float fx_debris_corners(const Debris *d, float out[8], int *tex_w, int *tex_h)
{
    const int w = d->kind == 0 ? 5 : 3, h = 3, hw = w / 2, hh = h / 2;
    const double ox = floor((double)d->x + 0.5), oy = floor((double)d->y + 0.5), c = cos((double)d->rot), s = sin((double)d->rot);
    const double lx[4] = { -hw, w - hw, w - hw, -hw }, ly[4] = { -hh, -hh, h - hh, h - hh };
    for (int i = 0; i < 4; i++) {
        const double sx = lx[i] * d->f;
        out[i * 2] = (float)(sx * c - ly[i] * s + ox);
        out[i * 2 + 1] = (float)(sx * s + ly[i] * c + oy);
    }
    *tex_w = w; *tex_h = h;
    const float a = d->life / 0.5f;
    return a > 1 ? 1.0f : a;
}
