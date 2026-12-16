/* Imprime todos os quadros do ratinho e os balões em texto (comparado com tests/ref_sprites.js). */
#include <stdio.h>
#include "../src/sprites.h"

int main(void)
{
    sprites_build();
    for (int bare = 0; bare < 2; bare++) for (int eyes = 0; eyes < 3; eyes++)
    for (int wing = 0; wing < 3; wing++) for (int legs = 0; legs < 2; legs++) {
        char L[SPR_CH][SPR_CW];
        sprites_layer(L, legs, eyes == EYES_DEAD, eyes == EYES_BLINK, wing, bare);
        printf("F wing=%d legs=%d eyes=%d bare=%d\n", wing, legs, eyes, bare);
        for (int y = 0; y < SPR_CH; y++) { fwrite(L[y], 1, SPR_CW, stdout); putchar('\n'); }
    }
    for (int slot = 0; slot < NUM_BALLOON_COLORS; slot++) {
        printf("B %d\n", sprites_balloon_color(slot));
        for (int y = 0; y < 8; y++) {
            for (int x = 0; x < 7; x++) {
                const uint32_t p = g_balloon_atlas[y * BAL_ATLAS_W + sprites_balloon_cell_x(slot) + x];
                char ch = '.';
                for (int i = 0; i < 16 && p; i++) {
                    const uint32_t rgb = sprites_pal_rgb(i);
                    const uint32_t want = ((rgb >> 16) & 0xFF) | (rgb & 0xFF00) | ((rgb & 0xFF) << 16) | 0x80000000u;
                    if (p == want) { ch = "0123456789abcdef"[i]; break; }
                }
                putchar(ch);
            }
            putchar('\n');
        }
    }
    for (int look = 0; look < NUM_LOOKS; look++) for (int kind = 0; kind < 2; kind++) {
        int cx, cy, w, h;
        sprites_debris_cell(kind, look, &cx, &cy, &w, &h);
        printf("D %s %d\n", kind ? "wing" : "needle", look);
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                const uint32_t p = g_balloon_atlas[(cy + y) * BAL_ATLAS_W + cx + x];
                char ch = '.';
                for (int i = 0; i < 16 && p; i++) if (p == sprites_pal_rgba(i)) { ch = "0123456789abcdef"[i]; break; }
                putchar(ch);
            }
            putchar('\n');
        }
    }
    for (int bare = 0; bare < 2; bare++) for (int eyes = 0; eyes < 3; eyes++)
    for (int wing = 0; wing < 3; wing++) for (int legs = 0; legs < 2; legs++) {
        int cx, cy;
        sprites_frame_cell(wing, legs, eyes, bare, &cx, &cy);
        printf("S wing=%d legs=%d eyes=%d bare=%d\n", wing, legs, eyes, bare);
        for (int y = 0; y < SPR_CH; y++) {
            for (int x = 0; x < SPR_CW; x++) {
                const uint32_t p = g_mouse_sil[0][(cy + y) * ATLAS_W + cx + x];
                putchar(p == 0 ? '.' : (p == sprites_pal_rgba(sprites_body_color(0)) ? '#' : '?'));
            }
            putchar('\n');
        }
    }
    return 0;
}
