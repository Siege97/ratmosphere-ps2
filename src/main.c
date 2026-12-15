/*
 * Ratmosphere PS2 - sandbox de física (gsKit + libpad).
 * A lógica vive em game.c (testada no PC); aqui só há vídeo e controle.
 * Fase em escala 2x, tudo com retângulos coloridos (sprites vêm depois).
 *
 * Controles:  D-pad = mover/direção do dash   X = bater asas   Quadrado = dash
 *             Círculo = estourar um balão     Triângulo = renascer   Start = pausa
 */
#include <stdio.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <libpad.h>
#include <math.h>
#include "game.h"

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

static void rect(const View *v, float x, float y, float w, float h, u32 rgb)
{
    float x0 = floorf(x + 0.5f), y0 = floorf(y + 0.5f);
    float x1 = floorf(x + w + 0.5f), y1 = floorf(y + h + 0.5f);
    if (x1 <= x0 || y1 <= y0) return;
    gsKit_prim_sprite(v->gs,
        v->ox + x0 * SCALE, v->oy + y0 * SCALE,
        v->ox + x1 * SCALE, v->oy + y1 * SCALE,
        1, GS_SETREG_RGBAQ((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 0x80, 0x00));
}

/* retângulo recortado à tela do jogo (as plataformas do chão passam das bordas) */
static void rect_clip(const View *v, float x, float y, float w, float h, u32 rgb)
{
    float x1 = x + w;
    if (x < 0) x = 0;
    if (x1 > SCR_W) x1 = SCR_W;
    rect(v, x, y, x1 - x, h, rgb);
}

static void draw_level(const View *v)
{
    for (int i = 0; i < g_nsolids; i++) {
        const Solid *s = &g_solids[i];
        switch (s->t) {
        case T_BRICK:
            rect_clip(v, s->x, s->y, s->w, s->h, 0x5F574F);
            rect_clip(v, s->x, s->y, s->w, 3, 0x00E436);               /* grama */
            break;
        case T_RUBBER:
            rect(v, s->x, s->y, s->w, s->h, s->flash > 0 ? 0xFFCCAA : 0xFF77A8);
            break;
        case T_SPIKE:
            rect(v, s->x, s->y, s->w, 3, 0xFFF1E8);
            rect(v, s->x + 1, s->y + 3, 2, 4, 0xC2C3C7);
            rect(v, s->x + 5, s->y + 3, 2, 4, 0xC2C3C7);
            break;
        case T_CHAIN:
            rect(v, s->x, s->y + game_chain_dy(s), s->w, 6, 0x83769C);
            break;
        default: break;
        }
    }
}

static void draw_lava(const View *v)
{
    for (int i = 0; i < 2; i++) {
        rect(v, g_pits[i].x, 216, g_pits[i].w, SCR_H - 216, 0xFF004D);
        rect(v, g_pits[i].x, 216, g_pits[i].w, 2, 0xFFA300);
    }
}

static void draw_mouse(const View *v, unsigned frame)
{
    const Mouse *m = &g_mouse;
    if (m->state == S_GONE) return;
    if (m->state == S_ALIVE && m->blink > 0 && ((frame >> 2) & 1)) return;   /* piscando = protegido */

    Rect hit[3], col[3];
    int n = game_rects(m, 0, hit);
    game_rects(m, 1, col);
    for (int k = 0; k < n; k++) {
        if (hit[k].kind != R_BAL) continue;
        rect(v, m->x + hit[k].ox, m->y + hit[k].oy, hit[k].w, hit[k].h, 0xFF004D);     /* balão (hitbox de ataque) */
        rect(v, m->x + col[k].ox, m->y + col[k].oy, col[k].w, col[k].h, 0x7E2553);     /* caixa de colisão com o cenário */
    }
    u32 body = m->state == S_ALIVE ? 0x29ADFF : (m->state == S_FALLING ? 0x83769C : 0x5F574F);
    rect(v, m->x + 1, m->y + 1, 6, 7, body);
    if (m->state == S_ALIVE) {                                   /* agulha / pés: 11x2 */
        float ax = m->facing > 0 ? m->x + 3 : m->x + 8 - (3 + 11);
        rect(v, ax, m->y + 6, 11, 2, 0xFFF1E8);
    }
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
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);

    View v = { gs, (gs->Width - SCR_W * SCALE) / 2, (gs->Height - SCR_H * SCALE) / 2 };
    const float dt = gs->Mode == GS_MODE_PAL ? 1.0f / 50.0f : 1.0f / 60.0f;

    game_init(0x2F6E2B1u);

    u16 prev = 0;
    int paused = 0;
    unsigned frame = 0;

    for (;;) {
        u16 btn = 0;
        struct padButtonStatus pad;
        if (padGetState(0, 0) == PAD_STATE_STABLE && padRead(0, 0, &pad))
            btn = 0xFFFF ^ pad.btns;
        const u16 edge = btn & ~prev;
        prev = btn;

        if (edge & PAD_START) paused = !paused;
        if (edge & PAD_TRIANGLE) game_respawn();
        if (edge & PAD_CIRCLE) game_pop_one();
        if (!paused) {
            Input in = game_make_input(!!(btn & PAD_LEFT), !!(btn & PAD_RIGHT), !!(btn & PAD_UP), !!(btn & PAD_DOWN),
                                       !!(edge & PAD_CROSS), !!(edge & PAD_SQUARE));
            game_step(&in, dt);
        }

        gsKit_clear(gs, GS_SETREG_RGBAQ(0, 0, 0, 0x80, 0x00));
        draw_level(&v);
        if (g_mouse.state == S_PLUNGE) { draw_mouse(&v, frame); draw_lava(&v); }   /* quem cai fica atrás da lava */
        else { draw_lava(&v); draw_mouse(&v, frame); }
        draw_hud(&v, paused);

        gsKit_queue_exec(gs);
        gsKit_sync_flip(gs);
        frame++;
    }
    return 0;
}
