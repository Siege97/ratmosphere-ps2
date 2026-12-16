/*
 * Ratmosphere PS2 - sandbox de física com sprites (gsKit + libpad).
 * A lógica vive em game.c e os sprites são gerados em sprites.c (ambos testados no PC);
 * aqui só há vídeo e controle. Fase em escala 2x: fundo pintado numa textura, lava/gosma/corrente animadas por quadro.
 *
 * Controles:  D-pad = mover/direção do dash   X = bater asas   Quadrado = dash
 *             Círculo = estourar um balão     Triângulo = renascer
 *             Select = mostrar hitboxes       Start = pausa
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <libpad.h>
#include <math.h>
#include "game.h"
#include "sprites.h"
#include "scenery.h"
#include "effects.h"

#define SCALE 2

static char padBuf[256] __attribute__((aligned(64)));

static void init_pad(void)
{
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    padInit(0);
    padPortOpen(0, 0, padBuf);
}

typedef struct { GSGLOBAL *gs; int ox, oy; } View;

static GSTEXTURE tex_mouse[NUM_LOOKS];
static GSTEXTURE tex_sil[NUM_LOOKS];          /* silhuetas: flash do ratinho na recarga do dash */
static GSTEXTURE tex_balloon;                 /* balões + tiles da corrente */
static GSTEXTURE tex_bg;                      /* tijolos, grama e espinhos */
#define ACTIVE_LOOKS 1                        /* só o azul por enquanto (VRAM); sobe para 4 com o multitap */
static int cur_alpha = 0x80;                 /* 0x80 = opaco; 0x40 = 50% (piscada de proteção) */

static void upload_texture(GSGLOBAL *gs, GSTEXTURE *t, void *mem, int w, int h)
{
    memset(t, 0, sizeof *t);
    t->Width = w;
    t->Height = h;
    t->PSM = GS_PSM_CT32;
    t->Mem = mem;
    t->Filter = GS_FILTER_NEAREST;
    t->Vram = gsKit_vram_alloc(gs, gsKit_texture_size(w, h, GS_PSM_CT32), GSKIT_ALLOC_USERBUFFER);
    gsKit_texture_upload(gs, t);
}

static float jsr(float v) { return floorf(v + 0.5f); }     /* Math.round do JavaScript */

static void rect(const View *v, float x, float y, float w, float h, u32 rgb)
{
    float x0 = jsr(x), y0 = jsr(y), x1 = jsr(x + w), y1 = jsr(y + h);
    if (x1 <= x0 || y1 <= y0) return;
    gsKit_prim_sprite(v->gs,
        v->ox + x0 * SCALE, v->oy + y0 * SCALE,
        v->ox + x1 * SCALE, v->oy + y1 * SCALE,
        1, GS_SETREG_RGBAQ((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, cur_alpha, 0x00));
}

/* retângulo recortado à tela do jogo (as plataformas do chão passam das bordas) */
static void rect_clip(const View *v, float x, float y, float w, float h, u32 rgb)
{
    float x1 = x + w;
    if (x < 0) x = 0;
    if (x1 > SCR_W) x1 = SCR_W;
    rect(v, x, y, x1 - x, h, rgb);
}

static void outline(const View *v, float x, float y, float w, float h, u32 rgb)
{
    rect(v, x, y, w, 1, rgb);
    rect(v, x, y + h - 1, w, 1, rgb);
    rect(v, x, y, 1, h, rgb);
    rect(v, x + w - 1, y, 1, h, rgb);
}

/* sprite texturizado recortado à tela do jogo; (u0,v0)-(u1,v1) em texels, podem estar invertidos (espelho) */
static void tsprite(const View *v, const GSTEXTURE *t, float x, float y, float w, float h,
                    float u0, float v0, float u1, float v1)
{
    const float cx0 = fmaxf(x, 0), cx1 = fminf(x + w, SCR_W);
    const float cy0 = fmaxf(y, 0), cy1 = fminf(y + h, SCR_H);
    if (cx1 <= cx0 || cy1 <= cy0) return;
    const float a0 = (cx0 - x) / w, a1 = (cx1 - x) / w, b0 = (cy0 - y) / h, b1 = (cy1 - y) / h;
    gsKit_prim_sprite_texture(v->gs, (GSTEXTURE *)t,
        v->ox + cx0 * SCALE, v->oy + cy0 * SCALE, u0 + (u1 - u0) * a0, v0 + (v1 - v0) * b0,
        v->ox + cx1 * SCALE, v->oy + cy1 * SCALE, u0 + (u1 - u0) * a1, v0 + (v1 - v0) * b1,
        1, GS_SETREG_RGBAQ(0x80, 0x80, 0x80, cur_alpha, 0x00));
}

/* ponte entre o cenário (scenery.c) e o GS: retângulo da paleta com opacidade 0..1 */
static void scenery_fill(void *ctx, int x, int y, int w, int h, int pal, double alpha)
{
    const int saved = cur_alpha;
    cur_alpha = (int)(alpha * 0x80 + 0.5);
    rect((const View *)ctx, (float)x, (float)y, (float)w, (float)h, sprites_pal_rgb(pal));
    cur_alpha = saved;
}

static void draw_background(const View *v)
{
    tsprite(v, &tex_bg, 0, 0, SCR_W, SCR_H, 0, 0, SCR_W, SCR_H);
}

static void draw_lava(const View *v) { scenery_draw_lava(scenery_fill, (void *)v, g_clock); }

static void draw_chains(const View *v)
{
    for (int i = 0; i < g_nsolids; i++) {
        const Solid *c = &g_solids[i];
        if (c->t != T_CHAIN) continue;
        const float cx = (float)(CHAIN_CELL_X + scenery_chain_tile(c) * 8);
        tsprite(v, &tex_balloon, c->x, c->y + game_chain_dy(c), 8, 8, cx, 0, cx + 8, 8);
    }
}

static void draw_slime(const View *v)
{
    for (int i = 0; i < g_nsolids; i++)
        if (g_solids[i].t == T_RUBBER) scenery_draw_slime(scenery_fill, (void *)v, &g_solids[i], g_clock);
}

/* linha de Bresenham, em pixels do jogo (a corda do balão) */
static void line_px(const View *v, int x0, int y0, int x1, int y1, u32 rgb)
{
    const int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        if (x0 >= 0 && x0 < SCR_W) rect(v, (float)x0, (float)y0, 1, 1, rgb);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* ratinho desenhado com o ponto de referência em x (permite repetir do outro lado da tela) */
static void draw_mouse_at(const View *v, const Mouse *m, float x)
{
    if (m->state == S_GONE) return;
    const int look = 0;
    const int hx = (int)jsr(x + 4), hy = (int)jsr(m->y + 1);       /* ANCH = 1 */

    if (m->state == S_ALIVE) {
        for (int i = 0; i < 2; i++) {
            if (!m->balloons[i]) continue;
            const int al = i ? m->ba_pl : m->ba_cl, ad = i ? m->ba_pd : m->ba_cd;
            const int bxl = hx - 4 + game_balx(m, i) + al;
            const int byy = hy - 2 + ad;                           /* hy - corda */
            line_px(v, bxl + 3, byy, hx + (int)jsr((i ? 1 : -1) * (1 - m->cen)), hy, 0xC2C3C7);
            const float cx = (float)sprites_balloon_cell_x(look);
            tsprite(v, &tex_balloon, (float)bxl, (float)(byy - 8), 7, 8, cx, 0, cx + 7, 8);
        }
    }

    const int isDown = m->state == S_DOWN;
    const int dead = isDown || m->state == S_FALLING || m->state == S_PLUNGE;
    const int eyes = dead ? EYES_DEAD : (game_idle_blink(m, look) ? EYES_BLINK : EYES_OPEN);
    int cx, cy;
    sprites_frame_cell(game_wing_frame(m), game_legs(m), eyes, isDown, &cx, &cy);

    const float ox = jsr(x + 4);
    const float left = m->facing > 0 ? ox - (SPR_BX + 4) : ox - (SPR_CW - (SPR_BX + 4));
    const float u0 = m->facing > 0 ? (float)cx : (float)(cx + SPR_CW);
    const float u1 = m->facing > 0 ? (float)(cx + SPR_CW) : (float)cx;
    if (isDown) {                                                  /* caído: de cabeça para baixo */
        const float top = jsr(m->y + 4) - SPR_BY;
        tsprite(v, &tex_mouse[look], left, top, SPR_CW, SPR_CH, u0, (float)(cy + SPR_CH), u1, (float)cy);
        for (int k = 0; k < 3; k++) {                              /* estrelinhas girando */
            const float a = g_clock * 5 + k * 2.1f;
            rect(v, jsr(hx + cosf(a) * 5), jsr(m->y - 1 + sinf(a) * 2), 1, 1, 0xFFEC27);
        }
    } else {
        const float top = jsr(m->y) - SPR_BY;
        const GSTEXTURE *tex = game_ring_frame(m) == 2 ? &tex_sil[look] : &tex_mouse[look];   /* 3º quadro do anel: silhueta */
        tsprite(v, tex, left, top, SPR_CW, SPR_CH, u0, (float)cy, u1, (float)(cy + SPR_CH));
    }
}

static void draw_mouse(const View *v, int show_hitbox)
{
    const Mouse *m = &g_mouse;
    cur_alpha = (m->blink > 0 && ((int)floorf(m->blink * 16)) % 2 == 0) ? 0x40 : 0x80;   /* piscada: 50% */
    draw_mouse_at(v, m, m->x);
    if (m->x + 4 < 30) draw_mouse_at(v, m, m->x + SCR_W);
    else if (m->x + 4 > SCR_W - 30) draw_mouse_at(v, m, m->x - SCR_W);
    cur_alpha = 0x80;

    if (show_hitbox && m->state != S_GONE) {
        Rect hit[3];
        const int n = game_rects(m, 0, hit);
        for (int k = 0; k < n; k++)
            outline(v, m->x + hit[k].ox, m->y + hit[k].oy, hit[k].w, hit[k].h, 0x00E436);
        if (m->state == S_ALIVE) {                                 /* agulha / pés */
            const float ax = m->facing > 0 ? m->x + 3 : m->x + 8 - (3 + 11);
            outline(v, ax, m->y + 6, 11, 2, 0xFF004D);
        }
    }
}

/* agulha e asa soltas no nocaute: quadrilátero girado (a ordem dos vértices é a de uma tira de triângulos: TL, TR, BL, BR) */
static void draw_debris(const View *v)
{
    for (int i = 0; i < g_ndebris; i++) {
        const Debris *d = &g_debris[i];
        if (d->x < 0 || d->x > SCR_W) continue;
        float c[8]; int tw, th, cx, cy, w, h;
        const int a = (int)(fx_debris_corners(d, c, &tw, &th) * 0x80 + 0.5f);
        sprites_debris_cell(d->kind, d->look, &cx, &cy, &w, &h);
        const float X[4] = { v->ox + c[0] * SCALE, v->ox + c[2] * SCALE, v->ox + c[6] * SCALE, v->ox + c[4] * SCALE };   /* TL TR BL BR */
        const float Y[4] = { v->oy + c[1] * SCALE, v->oy + c[3] * SCALE, v->oy + c[7] * SCALE, v->oy + c[5] * SCALE };
        gsKit_prim_quad_texture(v->gs, &tex_balloon,
            X[0], Y[0], (float)cx, (float)cy,
            X[1], Y[1], (float)(cx + w), (float)cy,
            X[2], Y[2], (float)cx, (float)(cy + h),
            X[3], Y[3], (float)(cx + w), (float)(cy + h),
            1, GS_SETREG_RGBAQ(0x80, 0x80, 0x80, a, 0x00));
    }
}

static void draw_ring(const View *v)
{
    const Mouse *m = &g_mouse;
    const int k = game_ring_frame(m);
    if (k < 0 || m->state == S_GONE) return;
    fx_ring_draw(scenery_fill, (void *)v, (int)jsr(m->x + 4), (int)jsr(m->y + 4), k, sprites_body_color(0));
}

static void draw_hud(const View *v, int paused)
{
    const Mouse *m = &g_mouse;
    rect(v, 4, 12, 6, 4, m->dashUsed ? 0x5F574F : 0x00E436);                      /* dash pronto */
    rect(v, 14, 12, 4, 4, m->balloons[0] ? 0xFF004D : 0x5F574F);
    rect(v, 20, 12, 4, 4, m->balloons[1] ? 0xFF004D : 0x5F574F);
    if (paused) {
        rect(v, 120, 100, 6, 16, 0xFFF1E8);
        rect(v, 130, 100, 6, 16, 0xFFF1E8);
    }
}

int main(void)
{
    SifInitRpc(0);
    init_pad();

    GSGLOBAL *gs = gsKit_init_global();
    gs->PrimAlphaEnable = GS_SETTING_ON;                           /* transparência dos sprites */
    gs->ZBuffering = GS_SETTING_OFF;                               /* desenhamos de trás para frente: economiza VRAM */
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gsKit_init_screen(gs);
    gsKit_set_primalpha(gs, GS_SETREG_ALPHA(0, 1, 0, 1, 0), 0);    /* mistura: Cs*As + Cd*(1-As) */

    sprites_build();
    scenery_build();                                               /* fundo + tiles da corrente (depois de sprites_build) */
    FlushCache(0);
    for (int i = 0; i < ACTIVE_LOOKS; i++) {
        upload_texture(gs, &tex_mouse[i], g_mouse_atlas[i], ATLAS_W, ATLAS_H);
        upload_texture(gs, &tex_sil[i], g_mouse_sil[i], ATLAS_W, ATLAS_H);
    }
    upload_texture(gs, &tex_balloon, g_balloon_atlas, BAL_ATLAS_W, BAL_ATLAS_H);
    upload_texture(gs, &tex_bg, g_bg_tex, BG_TEX_W, BG_TEX_H);

    gsKit_mode_switch(gs, GS_ONESHOT);

    View v = { gs, (gs->Width - SCR_W * SCALE) / 2, (gs->Height - SCR_H * SCALE) / 2 };
    const float dt = gs->Mode == GS_MODE_PAL ? 1.0f / 50.0f : 1.0f / 60.0f;

    game_init(0x2F6E2B1u);

    u16 prev = 0;
    int paused = 0, show_hitbox = 0;

    for (;;) {
        u16 btn = 0;
        struct padButtonStatus pad;
        if (padGetState(0, 0) == PAD_STATE_STABLE && padRead(0, 0, &pad))
            btn = 0xFFFF ^ pad.btns;
        const u16 edge = btn & ~prev;
        prev = btn;

        if (edge & PAD_START) paused = !paused;
        if (edge & PAD_SELECT) show_hitbox = !show_hitbox;
        if (edge & PAD_TRIANGLE) game_respawn();
        if (edge & PAD_CIRCLE) game_pop_one();
        if (!paused) {
            Input in = game_make_input(!!(btn & PAD_LEFT), !!(btn & PAD_RIGHT), !!(btn & PAD_UP), !!(btn & PAD_DOWN),
                                       !!(edge & PAD_CROSS), !!(edge & PAD_SQUARE));
            game_step(&in, dt);
        }

        gsKit_clear(gs, GS_SETREG_RGBAQ(0, 0, 0, 0x80, 0x00));
        View sv = v;                                                       /* a cena treme quando o ratinho bate no chão */
        if (g_shake > 0) {
            sv.ox += (int)jsr((game_rndf() - 0.5f) * 3) * SCALE;
            sv.oy += (int)jsr((game_rndf() - 0.5f) * 3) * SCALE;
        }
        draw_background(&sv);
        if (g_mouse.state == S_PLUNGE) draw_mouse(&sv, show_hitbox);       /* quem cai fica atrás da lava */
        draw_lava(&sv);
        draw_chains(&sv);
        draw_slime(&sv);
        if (g_mouse.state != S_PLUNGE) draw_mouse(&sv, show_hitbox);
        draw_debris(&sv);
        draw_ring(&sv);
        fx_draw(scenery_fill, &sv);                                        /* partículas por cima de tudo */
        draw_hud(&v, paused);

        gsKit_queue_exec(gs);
        gsKit_sync_flip(gs);
    }
    return 0;
}
