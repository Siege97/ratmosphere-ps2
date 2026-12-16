/* Atlas de glifos a partir da tabela FONT8. */
#include <string.h>
#include "font.h"

uint32_t g_font_atlas[FONT_ATLAS_W * FONT_ATLAS_H] __attribute__((aligned(128)));

void font_build(void)
{
    memset(g_font_atlas, 0, sizeof g_font_atlas);
    for (int c = 0; c < 96; c++) {
        const int ox = (c % FONT_COLS) * 8, oy = (c / FONT_COLS) * 8;
        for (int r = 0; r < 8; r++)
            for (int b = 0; b < 8; b++)
                if (FONT8[c][r] & (1 << (7 - b))) g_font_atlas[(oy + r) * FONT_ATLAS_W + ox + b] = 0x80FFFFFFu;
    }
}

int font_text_w(const char *s, int px) { return (int)strlen(s) * (px + 1) - 1; }   /* +1 px entre letras, como textW do jogo web */

int font_cell(char c, int *u, int *v)
{
    const int i = (unsigned char)c - 32;
    if (i <= 0 || i >= 96) return 0;
    *u = (i % FONT_COLS) * 8; *v = (i / FONT_COLS) * 8;
    return 1;
}
