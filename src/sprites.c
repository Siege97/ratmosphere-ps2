/* Ratmosphere - geração de sprites. Veja sprites.h. */
#include "sprites.h"
#include <math.h>
#include <string.h>

uint32_t g_mouse_atlas[NUM_LOOKS][ATLAS_W * ATLAS_H] __attribute__((aligned(128)));
uint32_t g_mouse_sil[NUM_LOOKS][ATLAS_W * ATLAS_H] __attribute__((aligned(128)));
uint32_t g_balloon_atlas[BAL_ATLAS_W * BAL_ATLAS_H] __attribute__((aligned(128)));

/* Paleta PICO-8 */
static const uint32_t PAL[16] = {
    0x000000, 0x1D2B53, 0x7E2553, 0x008751, 0xAB5236, 0x5F574F, 0xC2C3C7, 0xFFF1E8,
    0xFF004D, 0xFFA300, 0xFFEC27, 0x00E436, 0x29ADFF, 0x83769C, 0xFF77A8, 0xFFCCAA
};
uint32_t sprites_pal_rgb(int idx) { return PAL[idx]; }

static uint32_t rgba(uint32_t rgb)
{
    return ((rgb >> 16) & 0xFF) | (rgb & 0xFF00) | ((rgb & 0xFF) << 16) | 0x80000000u;
}
uint32_t sprites_pal_rgba(int idx) { return rgba(PAL[idx]); }

/* ---------- ratinho (pixel art 16x10 do usuário) ---------- */
#define SPR_X 8
#define SPR_Y 6
static const char *const SPRITE[10] = {
    "................",
    "...AAA..........",
    "..ABBAAAA.......",
    "..AABAAAAA......",
    "..AAAACDACDA....",
    "....ADBBBBB.....",
    "....AADBBB......",
    "....ADACCA.C....",
    ".....AAAA.ACCCC.",
    ".....A..A..AAAAC"
};
/* asinha branca: três poses (mid, up, down) */
static const int WING_POSE[3][6][2] = {
    { {0, 6}, {1, 6}, {2, 6}, {1, 7}, {2, 7}, {2, 8} },
    { {0, 5}, {1, 5}, {2, 5}, {1, 6}, {2, 6}, {2, 7} },
    { {3, 7}, {2, 8}, {3, 8}, {1, 9}, {2, 9}, {3, 9} }
};

void sprites_layer(char out[SPR_CH][SPR_CW], int legs, int dead, int blink, int wing, int bare)
{
    char rows[10][17];
    for (int y = 0; y < 10; y++) { memcpy(rows[y], SPRITE[y], 16); rows[y][16] = 0; }
    if (legs == 1) { rows[9][5] = '.'; rows[9][8] = '.'; rows[9][6] = 'A'; rows[9][7] = 'A'; }
    if (dead) { rows[4][6] = 'D'; rows[4][7] = 'A'; rows[4][9] = 'D'; rows[4][10] = 'A'; }
    else if (blink) { rows[4][6] = 'D'; rows[4][7] = 'D'; rows[4][9] = 'D'; rows[4][10] = 'D'; }
    if (bare) {                                              /* sem agulha nem asa */
        for (int y = 7; y <= 9; y++) for (int x = 11; x <= 15; x++) rows[y][x] = '.';
    } else {
        for (int k = 0; k < 6; k++) {
            const int cx = WING_POSE[wing][k][0], cy = WING_POSE[wing][k][1];
            if (rows[cy][cx] == '.') rows[cy][cx] = 'C';
        }
    }
    for (int y = 0; y < SPR_CH; y++) for (int x = 0; x < SPR_CW; x++) out[y][x] = '.';
    for (int y = 0; y < 10; y++) for (int x = 0; x < 16; x++) out[SPR_Y + y][SPR_X + x] = rows[y][x];
}

/* cores de cada jogador: azul, rosa, laranja, verde (body, light) */
static const int LOOK_BODY[NUM_LOOKS]  = { 12, 14, 9, 11 };
static const int LOOK_LIGHT[NUM_LOOKS] = { 6, 15, 15, 6 };
static const int LOOK_BALLOON[NUM_LOOKS] = { 8, 12, 14, 10 };   /* bc de cada vaga */

int sprites_balloon_color(int slot) { return LOOK_BALLOON[slot]; }
int sprites_body_color(int look) { return LOOK_BODY[look]; }

void sprites_frame_cell(int wing, int legs, int eyes, int bare, int *cx, int *cy)
{
    const int idx = ((bare * 3 + eyes) * 3 + wing) * 2 + legs;
    *cx = (idx % ATLAS_COLS) * SPR_CW;
    *cy = (idx / ATLAS_COLS) * SPR_CH;
}

static void build_mouse(int look)
{
    uint32_t *at = g_mouse_atlas[look];
    memset(at, 0, sizeof g_mouse_atlas[look]);
    const uint32_t col[4] = { rgba(PAL[LOOK_BODY[look]]), rgba(PAL[LOOK_LIGHT[look]]), rgba(PAL[7]), rgba(PAL[0]) };
    for (int bare = 0; bare < 2; bare++) for (int eyes = 0; eyes < 3; eyes++)
    for (int wing = 0; wing < 3; wing++) for (int legs = 0; legs < 2; legs++) {
        char L[SPR_CH][SPR_CW];
        sprites_layer(L, legs, eyes == EYES_DEAD, eyes == EYES_BLINK, wing, bare);
        int cx, cy;
        sprites_frame_cell(wing, legs, eyes, bare, &cx, &cy);
        for (int y = 0; y < SPR_CH; y++) for (int x = 0; x < SPR_CW; x++) {
            const char c = L[y][x];
            if (c == '.') continue;
            at[(cy + y) * ATLAS_W + cx + x] = col[c - 'A'];
        }
    }
    for (int i = 0; i < ATLAS_W * ATLAS_H; i++)                 /* silhueta: todo pixel opaco vira a cor do corpo */
        g_mouse_sil[look][i] = at[i] ? col[0] : 0;
}

/* ---------- balões (escala 1, formato de ovo com contorno e brilho) ---------- */
#define BW 7
#define BH 7          /* corpo */
#define BTOT 8        /* corpo + nó */
#define BKN 1

static int shade_of(int ci)
{
    switch (ci) { case 8: return 2; case 9: return 4; case 10: return 9; case 11: return 3;
                  case 12: return 1; case 13: return 2; case 14: return 2; default: return 5; }
}

static void norm(int x, int y, double *nx, double *ny)
{
    *nx = (x + 0.5 - BW / 2.0) / (BW / 2.0);
    *ny = (y + 0.5 - BH / 2.0) / (BH / 2.0);
}

static int inside(int x, int y)
{
    if (x < 0 || y < 0 || x >= BW || y >= BH) return 0;
    double nx0, ny;
    norm(x, y, &nx0, &ny);
    const double nx = nx0 / (1 - 0.14 * ny);                 /* ovo: mais estreito embaixo */
    return pow(fabs(nx), 2.3) + pow(fabs(ny), 2.3) <= 1;
}

static void build_balloon(int slot)
{
    const int ci = LOOK_BALLOON[slot];
    const int ox = slot * BAL_CELL_W;
    const uint32_t shade = rgba(PAL[shade_of(ci)]), base = rgba(PAL[ci]);
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) {
        if (!inside(x, y)) continue;
        const int rim = !inside(x - 1, y);                   /* borda esquerda escura separa os dois balões */
        double nx, ny;
        norm(x, y, &nx, &ny);
        uint32_t c = base;
        if (rim || 0.6 * nx + 0.8 * ny > 0.66) c = shade;
        else if (pow(nx + 0.42, 2) + pow(ny + 0.4, 2) < 0.06) c = rgba(PAL[7]);
        g_balloon_atlas[y * BAL_ATLAS_W + ox + x] = c;
    }
    for (int j = 0; j < BKN; j++) {                          /* nó */
        const int hw = BKN - 1 - j;
        const int l = (BW % 2) ? (BW - 1) / 2 - hw : BW / 2 - 1 - hw;
        const int r = (BW % 2) ? (BW - 1) / 2 + hw : BW / 2 + hw;
        for (int x = l; x <= r; x++) g_balloon_atlas[(BH + j) * BAL_ATLAS_W + ox + x] = shade;
    }
}

int sprites_balloon_cell_x(int slot) { return slot * BAL_CELL_W; }

/* ---------- detritos do nocaute: agulha (5x3, do sprite) e asa solta (3x3) ---------- */
void sprites_debris_cell(int kind, int look, int *cx, int *cy, int *w, int *h)
{
    *cy = 8; *h = 3;
    if (kind == 0) { *cx = look * 8; *w = 5; } else { *cx = 32; *w = 3; }
}

static void build_debris(void)
{
    for (int look = 0; look < NUM_LOOKS; look++) {
        const uint32_t col[4] = { rgba(PAL[LOOK_BODY[look]]), rgba(PAL[LOOK_LIGHT[look]]), rgba(PAL[7]), rgba(PAL[0]) };
        for (int y = 7; y <= 9; y++) for (int x = 11; x <= 15; x++) {
            const char ch = SPRITE[y][x];
            if (ch != '.') g_balloon_atlas[(8 + y - 7) * BAL_ATLAS_W + look * 8 + (x - 11)] = col[ch - 'A'];
        }
    }
    for (int k = 0; k < 6; k++)                               /* asa (pose "mid"), sempre branca */
        g_balloon_atlas[(8 + WING_POSE[0][k][1] - 6) * BAL_ATLAS_W + 32 + WING_POSE[0][k][0]] = rgba(PAL[7]);
}

void sprites_build(void)
{
    for (int i = 0; i < NUM_LOOKS; i++) build_mouse(i);
    memset(g_balloon_atlas, 0, sizeof g_balloon_atlas);
    for (int i = 0; i < NUM_BALLOON_COLORS; i++) build_balloon(i);
    build_debris();
    (void)BTOT;
}
