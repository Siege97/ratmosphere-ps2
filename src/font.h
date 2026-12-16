/*
 * Ratmosphere - fonte 8x8 do jogo web (Press Start 2P), ASCII 32..127.
 * O texto é desenhado a partir de um atlas 128x64 (16 colunas x 6 linhas de glifos), tingido por cor de vértice.
 * Sem dependências de PS2.
 */
#ifndef FONT_H
#define FONT_H

#include <stdint.h>

#define FONT_ATLAS_W 128
#define FONT_ATLAS_H 64
#define FONT_COLS 16

extern const unsigned char FONT8[96][8];                 /* 1 byte por linha, bit 7 = coluna da esquerda */
extern uint32_t g_font_atlas[FONT_ATLAS_W * FONT_ATLAS_H];   /* branco opaco onde há pixel, 0 no resto */

void font_build(void);
int font_text_w(const char *s, int px);                  /* largura em pixels do jogo (px = tamanho da letra) */
/* posição do glifo de c no atlas, em texels; devolve 0 se não há glifo (espaço ou fora do ASCII) */
int font_cell(char c, int *u, int *v);

#endif
