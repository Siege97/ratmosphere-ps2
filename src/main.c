/*
 * Ratmosphere PS2 - esqueleto inicial (gsKit + libpad).
 * Desenha a fase do jogo web (256x224) em escala 2x e move um quadrado com o D-pad.
 * NAO TESTADO em hardware/PCSX2 ainda: valide o build no GitHub Actions e no emulador.
 */
#include <stdio.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <libpad.h>

#define GW 256
#define GH 224
#define SCALE 2

typedef struct { int x, y, w, h; u8 r, g, b; } Tile;

/* Plataformas da fase (mesmas coordenadas do jogo web). */
static const Tile level[] = {
    {   0, 208,  48, 16, 0x5F, 0x57, 0x4F },
    {  72, 208,  40, 16, 0x5F, 0x57, 0x4F },
    { 144, 208,  40, 16, 0x5F, 0x57, 0x4F },
    { 208, 208,  48, 16, 0x5F, 0x57, 0x4F },
    {  38, 160,  28,  8, 0x5F, 0x57, 0x4F },
    { 190, 160,  28,  8, 0x5F, 0x57, 0x4F },
    { 112, 112,  32,  8, 0x5F, 0x57, 0x4F },
    {  26,  72,  20,  8, 0x5F, 0x57, 0x4F },
    { 210,  72,  20,  8, 0x5F, 0x57, 0x4F },
    { 112, 208,  32, 16, 0xFF, 0x77, 0xA8 },  /* gosma central */
    {  60, 128,  16,  8, 0xFF, 0x77, 0xA8 },
    { 180, 128,  16,  8, 0xFF, 0x77, 0xA8 },
    {  64,  20,   8,  8, 0xC2, 0xC3, 0xC7 },  /* espinhos */
    { 188,  20,   8,  8, 0xC2, 0xC3, 0xC7 },
    {   0,   0, 256,  8, 0x83, 0x76, 0x9C },  /* teto de corrente */
};

static char padBuf[256] __attribute__((aligned(64)));

static void init_pad(void)
{
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    padInit(0);
    padPortOpen(0, 0, padBuf);
}

static void rect(GSGLOBAL *gs, int ox, int oy, int x, int y, int w, int h, u8 r, u8 g, u8 b)
{
    gsKit_prim_sprite(gs,
        ox + x * SCALE, oy + y * SCALE,
        ox + (x + w) * SCALE, oy + (y + h) * SCALE,
        1, GS_SETREG_RGBAQ(r, g, b, 0x80, 0x00));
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

    const int ox = (gs->Width  - GW * SCALE) / 2;
    const int oy = (gs->Height - GH * SCALE) / 2;
    int px = 124, py = 104;

    for (;;) {
        struct padButtonStatus pad;
        if (padGetState(0, 0) == PAD_STATE_STABLE && padRead(0, 0, &pad)) {
            u16 btn = 0xFFFF ^ pad.btns;
            if (btn & PAD_LEFT)  px -= 2;
            if (btn & PAD_RIGHT) px += 2;
            if (btn & PAD_UP)    py -= 2;
            if (btn & PAD_DOWN)  py += 2;
        }

        gsKit_clear(gs, GS_SETREG_RGBAQ(0, 0, 0, 0x80, 0x00));
        for (unsigned i = 0; i < sizeof(level) / sizeof(level[0]); i++)
            rect(gs, ox, oy, level[i].x, level[i].y, level[i].w, level[i].h,
                 level[i].r, level[i].g, level[i].b);
        rect(gs, ox, oy, px, py, 8, 8, 0x29, 0xAD, 0xFF);   /* ratinho azul (placeholder) */

        gsKit_queue_exec(gs);
        gsKit_sync_flip(gs);
    }
    return 0;
}
