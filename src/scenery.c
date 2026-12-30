/* Ratmosphere - cenário. Veja scenery.h. */
#include "scenery.h"
#include "sprites.h"
#include <math.h>
#include <string.h>

uint32_t g_bg_tex[BG_TEX_W * BG_TEX_H] __attribute__((aligned(128)));

typedef struct { FillFn fn; void *ctx; double alpha; } Sink;
static void fill(Sink *s, int x, int y, int w, int h, int pal) { s->fn(s->ctx, x, y, w, h, pal, s->alpha); }

static double jsroundd(double v) { return floor(v + 0.5); }

/* ruído determinístico por posição (igual ao hh do jogo web: Math.imul em 32 bits) */
static double hh(int x, int y)
{
    uint32_t h = ((uint32_t)x * 374761393u) ^ ((uint32_t)y * 668265263u);
    h = (h ^ (h >> 13)) * 1274126177u;
    return (double)(h ^ (h >> 16)) / 4294967296.0;
}

/* pedra velha de castelo: tijolos acinzentados, rejunte escuro e musgo */
static void draw_bricks(Sink *g, int x, int y, int w, int h)
{
    fill(g, x, y, w, h, 5);
    int row = 0;
    for (int yy = y; yy < y + h; yy += 4, row++) {
        const int off = row % 2 ? 4 : 0;
        for (int xx = x - 8 + off; xx < x + w; xx += 8) {
            const int x0 = xx > x ? xx : x, x1 = (xx + 8) < (x + w) ? (xx + 8) : (x + w);
            const double tone = hh(xx, yy);
            if (tone < 0.22) fill(g, x0, yy, x1 - x0, 3, 13);
            if (tone < 0.5) fill(g, x0, yy, x1 - x0, 1, 6);                          /* luz no topo */
            else if (tone > 0.75 && x1 - x0 > 3) fill(g, x0 + 2, yy + 1, 1, 1, 0);  /* furinho */
        }
        fill(g, x, yy + 3, w, 1, 0);                                                 /* rejunte */
        for (int xx = x + off; xx < x + w; xx += 8) fill(g, xx, yy, 1, 3, 0);
    }
    for (int yy = y; yy < y + h; yy++) for (int xx = x; xx < x + w; xx++) {           /* musgo */
        const double top = fmax(0, 1 - (yy - y) / 10.0), r = hh(xx * 7 + 3, yy * 13 + 5);
        if (r < 0.025 + top * 0.09) {
            const int c = r < 0.01 + top * 0.03 ? 11 : 3;
            fill(g, xx, yy, 1, 1, c);
            if (hh(xx, yy + 99) < 0.4 && xx + 1 < x + w) fill(g, xx + 1, yy, 1, 1, c);
        }
    }
}

static void draw_grass(Sink *g, int x, int y, int w)
{
    fill(g, x, y, w, 3, 11);
    fill(g, x, y + 3, w, 1, 3);
    for (int xx = x; xx < x + w; xx++) {
        const double r = hh(xx, y * 3 + 1);
        if (r < 0.22) fill(g, xx, y + 1 + (r < 0.1 ? 1 : 0), 1, 1, 3);               /* tufos mais escuros */
        if (hh(xx, y + 57) < 0.35) {                                                  /* musgo pendurado */
            const int len = 1 + (int)floor(hh(xx, y + 31) * 3);
            for (int k = 0; k < len; k++) fill(g, xx, y + 4 + k, 1, 1, k == len - 1 ? 3 : 11);
        }
    }
    for (int xx = x + 3; xx < x + w; xx += 11) fill(g, xx, y, 1, 1, 10);
}

/* espinhos de aço (sprite do usuário, 8x8) */
static const char *const SPIKE[8] = { "77777777", "65666656", "55555555", "66755766", "66.55.66", "6......6", "7......7", "........" };
static void draw_spike(Sink *g, int x, int y, int flip)
{
    for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) {
        const char v = SPIKE[flip ? 7 - r : r][c];
        if (v == '.') continue;
        fill(g, x + c, y + r, 1, 1, v - '0');
    }
}

/* tijolos do cenário: x, y, w, h (já com a "arte" do chão recortada nas bordas da tela) e se têm grama em cima */
typedef struct { int x, y, w, h, grass; } BrickArt;
static const BrickArt BRICKS1[] = {
    { 0, 208, 80, 16, 1 }, { 104, 208, 40, 16, 1 }, { 176, 208, 40, 16, 1 }, { 240, 208, 80, 16, 1 },
    { 70, 160, 28, 8, 1 }, { 222, 160, 28, 8, 1 }, { 144, 112, 32, 8, 1 }, { 58, 72, 20, 8, 1 }, { 242, 72, 20, 8, 1 },
    { 10, 112, 26, 8, 1 }, { 284, 112, 26, 8, 1 }
};
static const BrickArt BRICKS2[] = {
    { 0, 216, 320, 8, 1 }, { 0, 128, 24, 8, 1 }, { 296, 128, 24, 8, 1 }, { 48, 168, 80, 8, 1 }, { 192, 168, 80, 8, 1 },
    { 88, 176, 8, 16, 0 }, { 224, 176, 8, 16, 0 }                    /* pilares: sem grama */
};

/* posições dos espinhos (mesmas de game.c; tabela própria para o fundo não depender da ordem de inicialização); flip = pontas para cima */
typedef struct { int x, y, flip; } SpikeArt;
static const SpikeArt SPIKES1[] = { { 96, 20, 0 }, { 216, 20, 0 } };
static const SpikeArt SPIKES2[] = {
    { 144, 8, 0 }, { 152, 8, 0 }, { 160, 8, 0 }, { 168, 8, 0 },
    { 120, 208, 1 }, { 128, 208, 1 }, { 136, 208, 1 }, { 144, 208, 1 }, { 152, 208, 1 },
    { 160, 208, 1 }, { 168, 208, 1 }, { 176, 208, 1 }, { 184, 208, 1 }, { 192, 208, 1 }
};

/* pinta o fundo da fase g_opts.level */
void scenery_paint_background(FillFn fn, void *ctx)
{
    Sink g = { fn, ctx, 1.0 };
    const int l2 = g_opts.level == 1;
    const BrickArt *bk = l2 ? BRICKS2 : BRICKS1;
    const int nb = l2 ? (int)(sizeof BRICKS2 / sizeof BRICKS2[0]) : (int)(sizeof BRICKS1 / sizeof BRICKS1[0]);
    const SpikeArt *sp = l2 ? SPIKES2 : SPIKES1;
    const int ns = l2 ? (int)(sizeof SPIKES2 / sizeof SPIKES2[0]) : (int)(sizeof SPIKES1 / sizeof SPIKES1[0]);
    for (int i = 0; i < nb; i++) {
        if (!bk[i].grass) { draw_bricks(&g, bk[i].x, bk[i].y, bk[i].w, bk[i].h); continue; }
        draw_bricks(&g, bk[i].x, bk[i].y + 4, bk[i].w, bk[i].h - 4);
        draw_grass(&g, bk[i].x, bk[i].y, bk[i].w);
    }
    for (int i = 0; i < ns; i++) draw_spike(&g, sp[i].x, sp[i].y, sp[i].flip);
}

/* ---------- lava ---------- */
void scenery_draw_lava(FillFn fn, void *ctx, double t)
{
    Sink g = { fn, ctx, 1.0 };
    for (int p = 0; p < g_npits; p++) {
        const int qx = (int)g_pits[p].x, w = (int)g_pits[p].w;
        const int x0 = qx, y0 = 216, h = SCR_H - 216;
        fill(&g, x0, y0 + 3, w, h - 3, 8);
        for (int y = y0 + 7; y < SCR_H; y += 6)
            for (int x = x0 + (fmod(y / 6.0, 2) != 0 ? 2 : 6); x < x0 + w - 2; x += 8) fill(&g, x, y, 3, 1, 9);
        for (int x = x0; x < x0 + w; x++) {                          /* superfície quase parada */
            const int wv = (int)jsroundd(sin(t * 1.4 + x * 0.3) * 0.62);
            fill(&g, x, y0 + 2 + wv, 1, 2, 9);
            fill(&g, x, y0 + 1 + wv, 1, 1, 10);
        }
        for (int sl = 0; sl < 2; sl++) {                              /* bolhas: sobem, estufam a superfície e estouram */
            const double per = 2.6 + sl * 1.1, st = t + qx * 0.37 + sl * 1.7;
            const int k = (int)floor(st / per);
            const double f = st - k * per;
            if (hh(k + sl * 31, qx) > 0.6) continue;
            const int bx = x0 + 3 + (int)floor(hh(k, qx + sl) * (w - 7));
            const double RISE = 1.0;
            if (f < RISE) {
                const int by = (int)jsroundd(y0 + 18 - (f / RISE) * 15);
                fill(&g, bx, by, 3, 3, 9);
                fill(&g, bx, by, 1, 1, 10);
                fill(&g, bx + 1, by + 1, 1, 1, 8);
            } else if (f < RISE + 0.14) {
                fill(&g, bx - 1, y0 + 1, 5, 1, 10);
                fill(&g, bx, y0, 3, 1, 10);
            } else if (f < RISE + 0.3) {
                const double d = (f - RISE - 0.14) / 0.16;
                fill(&g, bx - 1 - (int)jsroundd(d * 2), y0 - (int)jsroundd(d * 3), 1, 1, 10);
                fill(&g, bx + 3 + (int)jsroundd(d * 2), y0 - (int)jsroundd(d * 3), 1, 1, 10);
                fill(&g, bx + 1, y0 - 1 - (int)jsroundd(d * 4), 1, 1, 10);
            }
        }
    }
}

/* ---------- gosma translúcida: tiles vizinhos se fundem, só as bordas expostas têm contorno ---------- */
static int has_rubber(int x, int y)
{
    for (int i = 0; i < g_nsolids; i++)
        if (g_solids[i].t == T_RUBBER && (int)g_solids[i].x == x && (int)g_solids[i].y == y) return 1;
    return 0;
}

void scenery_draw_slime(FillFn fn, void *ctx, const Solid *r, double t)
{
    Sink g = { fn, ctx, 1.0 };
    const int x = (int)r->x, y = (int)r->y, fl = r->flash > 0;
    const int T = !has_rubber(x, y - 8), B = !has_rubber(x, y + 8), L = !has_rubber(x - 8, y), R = !has_rubber(x + 8, y);
    const int sq = fl ? 1 : 0;                                      /* ao ser atingida, achata */
    const int x0 = x + (L ? sq : 0), x1 = x + 8 - (R ? sq : 0), y0 = y + (T ? sq : 0), y1 = y + 8 - (B ? sq : 0);
    g.alpha = fl ? 0.8 : 0.58;
    fill(&g, x0, y0, x1 - x0, y1 - y0, fl ? 15 : 14);
    g.alpha = 0.5;                                                  /* miolo mais escuro embaixo */
    fill(&g, x0 + (L ? 1 : 0), y1 - 3, x1 - x0 - (L ? 1 : 0) - (R ? 1 : 0), 3, 2);
    g.alpha = 0.9;                                                  /* contorno só nas bordas expostas */
    if (T) fill(&g, x0 + (L ? 1 : 0), y0, x1 - x0 - (L ? 1 : 0) - (R ? 1 : 0), 1, 14);
    if (B) fill(&g, x0 + (L ? 1 : 0), y1 - 1, x1 - x0 - (L ? 1 : 0) - (R ? 1 : 0), 1, 14);
    if (L) fill(&g, x0, y0 + (T ? 1 : 0), 1, y1 - y0 - (T ? 1 : 0) - (B ? 1 : 0), 14);
    if (R) fill(&g, x1 - 1, y0 + (T ? 1 : 0), 1, y1 - y0 - (T ? 1 : 0) - (B ? 1 : 0), 14);
    g.alpha = 0.95;                                                 /* brilho */
    if (T) { fill(&g, x0 + 1 + (L ? 1 : 0), y0 + 1, 2, 1, 7); fill(&g, x0 + 1 + (L ? 1 : 0), y0 + 2, 1, 1, 7); }
    g.alpha = 0.55;                                                 /* bolhinhas que sobem devagar */
    const double ph = fmod(t * 0.5 + (x * 7 + y * 3) * 0.13, 1.0);
    /* No jogo web (x/8 + y/8) % 3 pode dar fração (ex.: 65,5); o canvas suaviza esse pixel em dois,
       cada um com a opacidade proporcional. Reproduzimos o mesmo efeito. */
    const double bx = x + 3 + fmod(x / 8.0 + y / 8.0, 3.0);
    const int by = y + 6 - (int)floor(ph * 5), ix = (int)floor(bx);
    const double fr = bx - ix;
    if (fr == 0) fill(&g, ix, by, 1, 1, 7);
    else {
        const double a = g.alpha;
        g.alpha = a * (1 - fr); fill(&g, ix, by, 1, 1, 7);
        g.alpha = a * fr;       fill(&g, ix + 1, by, 1, 1, 7);
    }
}

/* ---------- corrente ---------- */
static const char *const CHAIN[8] = { "................", "................", "7777766666......", "55......55......",
                                      "66......66777777", "55......55555555", "................", "5555555555......" };

/* a corrente pendurada (abaixo do teto) usa o mesmo desenho girado 90 graus, com os elos alternando ao longo de y */
static int chain_vertical(const Solid *c) { return c->y > 0; }
/* bloco (cadeado) na ponta das correntes penduradas; o preto do desenho é transparente */
static const char *const LOCK[8] = { "....5555", "77776666", "66665555", "77776666", "66665555", "77776666", "66665555", ".5776650" };
int scenery_chain_tile(const Solid *c) { return (chain_vertical(c) ? (int)c->y / 8 : (int)c->x / 8) % 2; }
int scenery_chain_cell_x(const Solid *c) { return c->lock ? LOCK_CELL_X : (chain_vertical(c) ? CHAIN_VCELL_X : CHAIN_CELL_X) + scenery_chain_tile(c) * 8; }
int scenery_chain_cell_y(const Solid *c) { return c->lock ? LOCK_CELL_Y : 0; }

void scenery_draw_chain_px(FillFn fn, void *ctx, const Solid *c)
{
    Sink g = { fn, ctx, 1.0 };
    const int off = scenery_chain_tile(c) ? 8 : 0, dy = game_chain_dy(c), dx = game_chain_dx(c);
    for (int r = 0; r < 8; r++) for (int k = 0; k < 8; k++) {
        const char v = c->lock ? LOCK[r][k] : chain_vertical(c) ? CHAIN[k][off + r] : CHAIN[r][off + k];
        if (v == '.') continue;
        fill(&g, (int)c->x + k + dx, (int)c->y + r + dy, 1, 1, v - '0');
    }
}

/* ---------- montagem das texturas ---------- */
static uint32_t pal_rgba(int idx)
{
    const uint32_t rgb = sprites_pal_rgb(idx);
    return ((rgb >> 16) & 0xFF) | (rgb & 0xFF00) | ((rgb & 0xFF) << 16) | 0x80000000u;
}

static void bg_fill(void *ctx, int x, int y, int w, int h, int pal, double alpha)
{
    (void)ctx; (void)alpha;
    const uint32_t c = pal_rgba(pal);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        const int px = x + i, py = y + j;
        if (px < 0 || py < 0 || px >= SCR_W || py >= SCR_H) continue;     /* o canvas recorta */
        g_bg_tex[py * BG_TEX_W + px] = c;
    }
}

void scenery_build_bg(void)
{
    const uint32_t black = pal_rgba(0);
    for (int i = 0; i < BG_TEX_W * BG_TEX_H; i++) g_bg_tex[i] = black;
    scenery_paint_background(bg_fill, NULL);
}

void scenery_build(void)
{
    scenery_build_bg();

    for (int tile = 0; tile < 2; tile++)                                    /* tiles da corrente no atlas pequeno */
        for (int r = 0; r < 8; r++) for (int k = 0; k < 8; k++) {
            const char v = CHAIN[r][tile * 8 + k];
            g_balloon_atlas[r * BAL_ATLAS_W + CHAIN_CELL_X + tile * 8 + k] = v == '.' ? 0 : pal_rgba(v - '0');
            const char w = CHAIN[k][tile * 8 + r];                          /* versão girada, para as correntes penduradas */
            g_balloon_atlas[r * BAL_ATLAS_W + CHAIN_VCELL_X + tile * 8 + k] = w == '.' ? 0 : pal_rgba(w - '0');
        }
    for (int r = 0; r < 8; r++) for (int k = 0; k < 8; k++) {                /* bloco da ponta */
        const char v = LOCK[r][k];
        g_balloon_atlas[(LOCK_CELL_Y + r) * BAL_ATLAS_W + LOCK_CELL_X + k] = v == '.' ? 0 : pal_rgba(v - '0');
    }
}
