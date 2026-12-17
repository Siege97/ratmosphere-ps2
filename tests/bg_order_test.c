/* Regressão: scenery_build() não pode depender de game_init() ter rodado antes (bug dos espinhos invisíveis). */
#include <stdio.h>
#include "../src/scenery.h"
#include "../src/sprites.h"

int main(void)
{
    sprites_build();
    scenery_build();                 /* de propósito, SEM game_init() antes (como estava no main.c) */
    /* o espinho em (64,20) tem aço claro (paleta 6/7) na primeira linha; o fundo ao redor é preto */
    const uint32_t black = 0x80000000u;
    int lit = 0;
    for (int y = 20; y < 28; y++) for (int x = 96; x < 104; x++) if (g_bg_tex[y * BG_TEX_W + x] != black) lit++;
    for (int y = 20; y < 28; y++) for (int x = 220; x < 228; x++) if (g_bg_tex[y * BG_TEX_W + x] != black) lit++;
    if (lit < 20) { printf("FALHOU: espinhos ausentes do fundo (pixels=%d)\n", lit); return 1; }
    printf("espinhos presentes no fundo mesmo sem game_init (%d pixels)\n", lit);
    return 0;
}
