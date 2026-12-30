/* Imprime o fundo e todas as chamadas de desenho do cenário (comparado com tests/ref_scenery.js). */
#include <stdio.h>
#include <string.h>
#include "../src/scenery.h"
#include "../src/sprites.h"

static int vgrid[8][8], vbase_y;
static void vgrid_fill(void *ctx, int x, int y, int w, int h, int pal, double alpha)
{
    (void)ctx; (void)alpha;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        const int gx = x + i - 40, gy = y + j - vbase_y;
        if (gx >= 0 && gx < 8 && gy >= 0 && gy < 8) vgrid[gy][gx] = pal + 1;
    }
}

static void log_fill(void *ctx, int x, int y, int w, int h, int pal, double alpha)
{
    (void)ctx;
    printf("%d %.3f %d %d %d %d\n", pal, alpha, x, y, w, h);
}

int main(void)
{
    game_init(1);
    sprites_build();
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++)       /* o espaço do bloco da ponta no atlas tem que estar livre antes de scenery_build */
        if (g_balloon_atlas[(LOCK_CELL_Y + y) * BAL_ATLAS_W + LOCK_CELL_X + x]) { fprintf(stderr, "atlas: espaço do bloco já usado\n"); return 1; }
    scenery_build();

    printf("BG\n");
    for (int y = 0; y < SCR_H; y++) {
        for (int x = 0; x < SCR_W; x++) {
            const uint32_t p = g_bg_tex[y * BG_TEX_W + x];
            char ch = '?';
            for (int i = 0; i < 16; i++) {
                const uint32_t rgb = sprites_pal_rgb(i);
                if (p == (((rgb >> 16) & 0xFF) | (rgb & 0xFF00) | ((rgb & 0xFF) << 16) | 0x80000000u)) { ch = "0123456789abcdef"[i]; break; }
            }
            putchar(ch);
        }
        putchar('\n');
    }

    const double ts[] = { 0, 0.37, 1.1, 2.6, 5.05, 9.9, 33.3 };
    for (unsigned i = 0; i < sizeof ts / sizeof ts[0]; i++) {
        printf("LAVA %.2f\n", ts[i]);
        scenery_draw_lava(log_fill, NULL, ts[i]);
    }

    const double st[] = { 0, 0.5, 1.7 };
    for (unsigned a = 0; a < sizeof st / sizeof st[0]; a++)
        for (int fl = 0; fl < 2; fl++) {
            int n = 0;
            for (int i = 0; i < g_nsolids; i++) {
                if (g_solids[i].t != T_RUBBER) continue;
                g_solids[i].flash = fl ? 0.12f : 0;
                printf("SLIME t=%.2f flash=%d n=%d\n", st[a], fl, n++);
                scenery_draw_slime(log_fill, NULL, &g_solids[i], st[a]);
            }
        }

    g_clock = 3.0f;
    int n = 0;
    for (int i = 0; i < g_nsolids; i++) {
        Solid *c = &g_solids[i];
        if (c->t != T_CHAIN) continue;
        if (n % 3 == 0) { c->hit_on = 1; c->hit_t0 = g_clock - 0.01f * n; c->hit_amp = (n % 2) ? 1.6f : 2.0f; }
        printf("CHAIN n=%d\n", n);
        scenery_draw_chain_px(log_fill, NULL, c);
        n++;
    }

    printf("TILES\n");
    for (int tile = 0; tile < 2; tile++) {
        for (int y = 0; y < 8; y++) {
            for (int x = 0; x < 8; x++) {
                const uint32_t p = g_balloon_atlas[y * BAL_ATLAS_W + CHAIN_CELL_X + tile * 8 + x];
                char ch = '.';
                for (int i = 0; i < 16 && p; i++) {
                    const uint32_t rgb = sprites_pal_rgb(i);
                    if (p == (((rgb >> 16) & 0xFF) | (rgb & 0xFF00) | ((rgb & 0xFF) << 16) | 0x80000000u)) { ch = "0123456789abcdef"[i]; break; }
                }
                putchar(ch);
            }
            putchar('\n');
        }
    }
        /* as duas fases: sólidos na ordem de criação, buracos, pontos de nascimento e (fase 2) fundo, gosma e correntes */
    static const char *const NAMES[] = { "wall", "brick", "rubber", "spike", "chain" };
    for (int lv = 0; lv < 2; lv++) {
        game_set_level(lv);
        printf("LEVEL %d\n", lv);
        for (int i = 0; i < g_nsolids; i++)
            printf("SOLID %s %d %d %d %d\n", NAMES[g_solids[i].t], (int)g_solids[i].x, (int)g_solids[i].y, (int)g_solids[i].w, (int)g_solids[i].h);
        printf("LOCKS ");
        { int first = 1; for (int i = 0; i < g_nsolids; i++) if (g_solids[i].lock) { printf("%s%d,%d", first ? "" : " ", (int)g_solids[i].x, (int)g_solids[i].y); first = 0; } }
        printf("\n");
        for (int i = 0; i < g_npits; i++) printf("PIT %d %d %d %d\n", (int)g_pits[i].x, (int)g_pits[i].y, (int)g_pits[i].w, (int)g_pits[i].h);
        for (int i = 0; i < game_spawn_count(); i++) { float x, y; game_spawn_get(i, &x, &y); printf("SPAWN %d %d\n", (int)x, (int)y); }
        if (lv == 0) continue;
        scenery_build_bg();
        printf("BG\n");
        for (int y = 0; y < SCR_H; y++) {
            for (int x = 0; x < SCR_W; x++) {
                const uint32_t p = g_bg_tex[y * BG_TEX_W + x];
                char ch = '?';
                for (int i = 0; i < 16; i++) {
                    const uint32_t rgb = sprites_pal_rgb(i);
                    if (p == (((rgb >> 16) & 0xFF) | (rgb & 0xFF00) | ((rgb & 0xFF) << 16) | 0x80000000u)) { ch = "0123456789abcdef"[i]; break; }
                }
                putchar(ch);
            }
            putchar('\n');
        }
        for (int tile = 0; tile < 2; tile++) {                  /* tile vertical do atlas == desenho da corrente pendurada (y = 8 -> tile 1, y = 16 -> tile 0) */
            Solid vc = { 0 }; vc.t = T_CHAIN; vc.x = 40; vc.y = tile ? 8 : 16;
            if (scenery_chain_cell_x(&vc) != CHAIN_VCELL_X + tile * 8) { fprintf(stderr, "tile vertical errado\n"); return 1; }
            memset(vgrid, 0, sizeof vgrid);
            vbase_y = (int)vc.y;
            scenery_draw_chain_px(vgrid_fill, NULL, &vc);
            for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
                const uint32_t p = g_balloon_atlas[y * BAL_ATLAS_W + CHAIN_VCELL_X + tile * 8 + x];
                const int want = vgrid[y][x];
                const int have = p ? 1 : 0;
                if ((want > 0) != have) { fprintf(stderr, "tile vertical %d diferente em (%d,%d)\n", tile, x, y); return 1; }
            }
        }
        {   /* bloco da ponta: tile do atlas == desenho por pixel, e só o último elo de cada coluna é bloco */
            Solid lk = { 0 }; lk.t = T_CHAIN; lk.x = 40; lk.y = 80; lk.lock = 1;
            memset(vgrid, 0, sizeof vgrid);
            vbase_y = 80;
            scenery_draw_chain_px(vgrid_fill, NULL, &lk);
            for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
                const int have = g_balloon_atlas[(scenery_chain_cell_y(&lk) + y) * BAL_ATLAS_W + scenery_chain_cell_x(&lk) + x] ? 1 : 0;
                if ((vgrid[y][x] > 0) != have) { fprintf(stderr, "bloco da ponta diferente em (%d,%d)\n", x, y); return 1; }
            }
            int nlock = 0;
            for (int i = 0; i < g_nsolids; i++) if (g_solids[i].lock) nlock++;
            if (nlock != 4) { fprintf(stderr, "esperava 4 blocos, achei %d\n", nlock); return 1; }
        }
        int k = 0;
        for (int i = 0; i < g_nsolids; i++) {
            if (g_solids[i].t != T_RUBBER) continue;
            g_solids[i].flash = k % 2 ? 0.12f : 0;
            printf("SLIME2 n=%d\n", k);
            scenery_draw_slime(log_fill, NULL, &g_solids[i], 0.5);
            k++;
        }
        g_clock = 3.0f;
        k = 0;
        for (int i = 0; i < g_nsolids; i++) {
            Solid *c = &g_solids[i];
            if (c->t != T_CHAIN) continue;
            if (k % 4 == 0) { c->hit_on = 1; c->hit_t0 = g_clock - 0.01f * k; c->hit_amp = 1.6f + 0.1f * k; c->hit_dir = k % 8 == 0 ? 1 : -1; }
            printf("CHAIN2 n=%d\n", k);
            scenery_draw_chain_px(log_fill, NULL, c);
            k++;
        }
    }
    return 0;
}
