/* Imprime o desenho dos efeitos (anel, partículas, geometria dos detritos); comparado com tests/ref_effects.js. */
#include <stdio.h>
#include <math.h>
#include "../src/effects.h"

static void log_fill(void *ctx, int x, int y, int w, int h, int pal, double alpha)
{
    (void)ctx;
    printf("%d %.3f %d %d %d %d\n", pal, alpha, x, y, w, h);
}

static double z(double v) { return fabs(v) < 0.0005 ? 0.0 : v; }   /* evita "-0.000" */

int main(void)
{
    game_init(1);

    for (int k = 0; k < 3; k++) {
        printf("RING k=%d\n", k);
        fx_ring_draw(log_fill, NULL, 100, 50, k, 12);
    }

    /* valores exatamente representáveis em float, para a comparação com o JS (double) ser exata */
    const Fx list[] = {
        { 12.25f, 40.5f, 0, 0, 0, 0.3f, 0.3f, 7, 1 },
        { 80.75f, 100.25f, 0, 0, 0, 0.125f, 0.5f, 8, 1 },
        { 200.5f, 20.75f, 0, 0, 0, 0.25f, 0.5f, 10, 2 },
        { 33.0f, 66.0f, 0, 0, 0, 0.0625f, 0.25f, 9, 1 },
        { 150.5f, 150.5f, 0, 0, 0, 0.5f, 0.5f, 3, 2 },
    };
    printf("FX\n");
    g_nfx = 0;
    for (unsigned i = 0; i < sizeof list / sizeof list[0]; i++) g_fx[g_nfx++] = list[i];
    g_fx[0].life = 0.25f; g_fx[0].max = 0.25f;                 /* 0.3 não é exato em float */
    fx_draw(log_fill, NULL);

    const Debris ds[] = {
        { 0, 1, 0, 100.25f, 50.5f, 0, 0, 0.5f, 0, 0.25f },
        { 1, -1, 0, 100.25f, 50.5f, 0, 0, 0.5f, 0, 0.125f },
        { 0, -1, 0, 20.0f, 30.0f, 0, 0, -1.25f, 0, 2.0f },
        { 1, 1, 0, 200.75f, 90.25f, 0, 0, 3.0f, 0, 0.375f },
        { 0, 1, 0, 128.0f, 112.0f, 0, 0, 0.0f, 0, 1.0f },
    };
    printf("DEBRIS\n");
    for (unsigned i = 0; i < sizeof ds / sizeof ds[0]; i++) {
        float c[8]; int tw, th;
        const float a = fx_debris_corners(&ds[i], c, &tw, &th);
        printf("%d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f\n", ds[i].kind, a,
               z(c[0]), z(c[1]), z(c[2]), z(c[3]), z(c[4]), z(c[5]), z(c[6]), z(c[7]));
    }
    return 0;
}
