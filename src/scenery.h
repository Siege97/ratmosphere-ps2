/*
 * Ratmosphere - cenário (tijolos, grama, espinhos, lava, gosma, corrente).
 * Port de drawBricks/drawGrass/drawSpike/drawLava/drawSlime/drawChain do jogo web.
 * Sem dependências de PS2: o desenho sai por um callback "preencher retângulo",
 * então o mesmo código pinta a textura do fundo, vira primitivas do GS e é testado no PC.
 */
#ifndef SCENERY_H
#define SCENERY_H

#include <stdint.h>
#include "game.h"

#define BG_TEX_W 512           /* potência de 2 para o GS; a tela do jogo usa as 320 primeiras colunas */
#define BG_TEX_H 256           /* e as 224 primeiras linhas */

/* preenche um retângulo com a cor da paleta PICO-8 (pal_idx) e opacidade alpha (0..1) */
typedef void (*FillFn)(void *ctx, int x, int y, int w, int h, int pal_idx, double alpha);

extern uint32_t g_bg_tex[BG_TEX_W * BG_TEX_H];   /* fundo estático em RGBA do GS */

/* pinta tijolos, grama e espinhos sobre preto em g_bg_tex; e os tiles da corrente no atlas pequeno */
void scenery_build(void);

void scenery_build_bg(void);                                  /* repinta só o fundo da fase atual (g_opts.level) em g_bg_tex */
void scenery_paint_background(FillFn fn, void *ctx);          /* sem o preto de fundo */
void scenery_draw_lava(FillFn fn, void *ctx, double t);
void scenery_draw_slime(FillFn fn, void *ctx, const Solid *rubber, double t);
void scenery_draw_chain_px(FillFn fn, void *ctx, const Solid *chain);   /* versão em pixels (usada nos testes) */

/* tiles da corrente (8x8) dentro de g_balloon_atlas: tile 0 = colunas 0..7, tile 1 = colunas 8..15 */
#define CHAIN_CELL_X 32                                             /* corrente do teto (horizontal): 2 tiles de 8 px */
#define CHAIN_VCELL_X 48                                            /* corrente pendurada (vertical, y > 0): 2 tiles de 8 px */
int scenery_chain_tile(const Solid *chain);                   /* 0 ou 1 conforme a coluna (teto) ou a linha (pendurada) do elo */
#define LOCK_CELL_X 48                                              /* bloco da ponta das correntes penduradas: 8x8 em (48, 8) */
#define LOCK_CELL_Y 8
int scenery_chain_cell_x(const Solid *chain);                 /* x do tile da corrente (ou do bloco) no atlas pequeno */
int scenery_chain_cell_y(const Solid *chain);                 /* y do tile (0, ou LOCK_CELL_Y para o bloco) */

#endif
