/*
 * Ratmosphere - geração dos sprites em código (sem arquivos de imagem).
 * Port de composeFrame / getFrame / balloonSprite do jogo web.
 * Sem dependências de PS2: o main.c só envia os buffers para a VRAM.
 * Formato dos pixels: RGBA8888 do GS (R | G<<8 | B<<16 | A<<24, alfa 0x80 = opaco).
 */
#ifndef SPRITES_H
#define SPRITES_H

#include <stdint.h>

#define SPR_CW 24                /* quadro do ratinho */
#define SPR_CH 20
#define SPR_BX 10                /* origem do quadro (BX,BY do jogo web) */
#define SPR_BY 8

#define NUM_LOOKS 4
#define ATLAS_W 256
#define ATLAS_H 128
#define ATLAS_COLS 10
#define BAL_ATLAS_W 64
#define BAL_ATLAS_H 16
#define BAL_CELL_W 8
#define NUM_BALLOON_COLORS 4

enum { WING_MID = 0, WING_UP = 1, WING_DOWN = 2 };
enum { EYES_OPEN = 0, EYES_BLINK = 1, EYES_DEAD = 2 };

extern uint32_t g_mouse_atlas[NUM_LOOKS][ATLAS_W * ATLAS_H];
extern uint32_t g_mouse_sil[NUM_LOOKS][ATLAS_W * ATLAS_H];   /* mesmos quadros, todos os pixels na cor do corpo (flash da recarga do dash) */
extern uint32_t g_balloon_atlas[BAL_ATLAS_W * BAL_ATLAS_H];
/* g_balloon_atlas: balões (x 0..31, y 0..7), tiles da corrente (x 32..47, y 0..7, escritos por scenery.c),
   agulhas por cor (x = 8*look, y 8..10, 5x3) e asa solta (x 32, y 8..10, 3x3) */

void sprites_build(void);

/* célula do quadro no atlas (em texels) */
void sprites_frame_cell(int wing, int legs, int eyes, int bare, int *cx, int *cy);
/* célula do balão da cor indexada (0..3) no atlas de balões */
int sprites_balloon_cell_x(int color_slot);
/* cor de balão (índice da paleta PICO-8) do slot de jogador */
int sprites_balloon_color(int slot);

/* para testes: camada de letras (A pelo, B claro, C branco, D preto, '.' vazio) */
void sprites_layer(char out[SPR_CH][SPR_CW], int legs, int dead, int blink, int wing, int bare);
/* para testes: cor RGB (0xRRGGBB) da paleta */
uint32_t sprites_pal_rgb(int idx);
/* cor da paleta no formato do GS (alfa 0x80) */
uint32_t sprites_pal_rgba(int idx);
/* detritos do nocaute: kind 0 = agulha, 1 = asa */
void sprites_debris_cell(int kind, int look, int *cx, int *cy, int *w, int *h);
/* cor do corpo do ratinho (índice da paleta) */
int sprites_body_color(int look);

#endif
