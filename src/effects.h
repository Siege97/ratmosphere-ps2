/*
 * Ratmosphere - efeitos visuais: partículas, anel de recarga do dash e detritos do nocaute.
 * Port de puff/burst/drawRings/drawDebris do jogo web. Sem dependências de PS2.
 */
#ifndef EFFECTS_H
#define EFFECTS_H

#include "game.h"
#include "scenery.h"      /* FillFn */

#define MAX_FX 512
#define MAX_DEBRIS 8

typedef struct { float x, y, vx, vy, g, life, max; int c, sz; } Fx;
/* kind 0 = agulha, 1 = asa; f = lado em que o ratinho olhava (-1/+1) */
typedef struct { int kind, f, look; float x, y, vx, vy, rot, vr, life; } Debris;

extern Fx g_fx[MAX_FX];
extern int g_nfx;
extern Debris g_debris[MAX_DEBRIS];
extern int g_ndebris;

void fx_clear(void);
void fx_add(float x, float y, float vx, float vy, float g, float life, int c, int sz);
void fx_puff(float x, float y, int n, float spread, int down);   /* poeirinha branca */
void fx_burst(float cx, float cy, int color);                    /* estouro de balão */
void fx_spawn_debris(float mx, float my, int facing, int look);  /* agulha e asa soltas */
void fx_step(float dt);

/* desenho via callback (mesmo esquema do scenery.c) */
void fx_draw(FillFn fn, void *ctx);                               /* todas as partículas */
void fx_ring_draw(FillFn fn, void *ctx, int cx, int cy, int frame, int pal_color);   /* frame 0..2 */
/* cantos do detrito já girado/espelhado, em pixels do jogo: TL, TR, BR, BL; devolve a opacidade */
float fx_debris_corners(const Debris *d, float out[8], int *tex_w, int *tex_h);

#endif
