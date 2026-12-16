/* Imprime cada glifo do atlas e a largura de alguns textos, para comparar com o jogo web (ref_font.js). */
#include <stdio.h>
#include "../src/font.h"

int main(void)
{
    font_build();
    for (int c = 33; c < 127; c++) {
        int u, v;
        if (!font_cell((char)c, &u, &v)) { printf("G %d nenhum\n", c); continue; }
        printf("G %d", c);
        for (int r = 0; r < 8; r++) {
            int bits = 0;
            for (int b = 0; b < 8; b++) if (g_font_atlas[(v + r) * FONT_ATLAS_W + u + b]) bits |= 1 << (7 - b);
            printf(" %02x", bits);
        }
        printf("\n");
    }
    printf("W %d %d %d\n", font_text_w("RATMOSPHERE", 16), font_text_w("0", 8), font_text_w("APERTE START PARA INICIAR", 8));
    return 0;
}
