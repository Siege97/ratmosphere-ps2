/* Testes headless da lógica (game.c). Rode com tests/run.sh */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "../src/game.h"
#include "../src/effects.h"

#define DT (1.0f / 60.0f)
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FALHOU: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static void step1(const Input *in, float dt) { Input p[GAME_MAX_PADS] = {{0}}; p[0] = *in; game_step(p, dt); }
static void run(const Input *in, int frames) { for (int i = 0; i < frames; i++) step1(in, DT); }
static Input none(void) { Input i = {0}; return i; }

static void test_gravity_and_landing(void)
{
    game_init(1);
    Input in = none();
    run(&in, 60 * 4);
    CHECK(g_mouse.state == S_ALIVE, "estado deveria ser vivo, é %d", g_mouse.state);
    CHECK(g_mouse.grounded, "deveria ter pousado numa plataforma");
    int ok = 0;
    for (int i = 0; i < g_nsolids; i++)
        if (g_solids[i].t == T_BRICK && fabsf(g_mouse.y + 8 - g_solids[i].y) < 0.1f) ok = 1;
    CHECK(ok, "pé deveria estar no topo de um tijolo (y=%.2f)", g_mouse.y);
}

static void test_flap_rises_and_chain_pushes_down(void)
{
    game_init(2);
    Input idle = none();
    run(&idle, 60 * 2);
    float y0 = g_mouse.y, miny = y0;
    int chain_hit = 0;
    for (int f = 0; f < 60 * 8; f++) {
        Input in = none();
        in.flap = (f % 8) == 0;
        step1(&in, DT);
        if (g_mouse.y < miny) miny = g_mouse.y;
        for (int i = 0; i < g_nsolids; i++) if (g_solids[i].t == T_CHAIN && g_solids[i].hit_on) chain_hit = 1;
    }
    CHECK(miny < y0 - 20, "bater asas deveria subir (y0=%.1f min=%.1f)", y0, miny);
    CHECK(miny > 6, "não pode atravessar o teto (min=%.1f)", miny);
    CHECK(chain_hit, "deveria ter batido na corrente");
}

static void test_side_hit_on_hanging_chain(void)
{
    game_init(3);
    game_set_level(1);                       /* fase 2: coluna de corrente em x = 40, de y = 8 a 88 */
    Input idle = none();
    run(&idle, 2);
    g_mouse.x = 18; g_mouse.y = 40; g_mouse.vx = 80; g_mouse.vy = 0; g_mouse.grounded = 0;
    float maxx = 0, minvx = 0, maxheat = 0;
    int hit = 0, dirr = 0, dashbefore = g_mouse.dashUsed;
    for (int f = 0; f < 45; f++) {
        step1(&idle, DT);
        if (g_mouse.x > maxx) maxx = g_mouse.x;
        if (g_mouse.vx < minvx) minvx = g_mouse.vx;
        if (g_mouse.chainHeat > maxheat) maxheat = g_mouse.chainHeat;
        for (int i = 0; i < g_nsolids; i++)
            if (g_solids[i].t == T_CHAIN && g_solids[i].y > 0 && g_solids[i].x == 40 && g_solids[i].hit_on) { hit = 1; dirr = g_solids[i].hit_dir; }
    }
    CHECK(maxx < 40, "o ratinho não pode atravessar a corrente pendurada (x máx = %.1f)", maxx);
    CHECK(minvx < -40, "bater de lado na corrente devolve o ratinho para trás (vx mín = %.1f)", minvx);
    CHECK(hit, "bater de lado deve balançar a corrente");
    CHECK(dirr == 1, "a corrente balança para longe do ratinho (dir %d)", dirr);
    CHECK(maxheat > 0.5f, "a batida lateral conta no contador da corrente (%.2f)", maxheat);
    CHECK(g_mouse.dashUsed == dashbefore, "corrente não recarrega o dash");
}

static void test_lock_stuns(void)
{
    game_init(4);
    game_set_level(1);                       /* o bloco da coluna x = 40 fica em y = 80 */
    Input idle = none();
    run(&idle, 2);
    /* batida de lado no bloco: atordoa por 0,10 s */
    g_mouse.x = 18; g_mouse.y = 90; g_mouse.vx = 80; g_mouse.vy = 0; g_mouse.grounded = 0; g_mouse.stun = 0;
    float maxstun = 0;
    int f = 0;
    for (; f < 40 && maxstun == 0; f++) { step1(&idle, DT); if (g_mouse.stun > maxstun) maxstun = g_mouse.stun; }
    CHECK(maxstun > 0.08f && maxstun <= 0.10f + 1e-4f, "bater no bloco atordoa por 0,10 s (stun = %.3f)", maxstun);
    Input flap = none(); flap.flap = 1; flap.dir = -1;
    const float vy0 = g_mouse.vy;
    step1(&flap, DT);
    CHECK(g_mouse.vy >= vy0, "atordoado não bate asas (vy %.1f -> %.1f)", vy0, g_mouse.vy);
    for (int i = 0; i < 12; i++) step1(&idle, DT);
    CHECK(g_mouse.stun <= 0, "o atordoamento acaba (stun = %.3f)", g_mouse.stun);
    const float vy1 = g_mouse.vy;
    step1(&flap, DT);
    CHECK(g_mouse.vy < vy1, "depois do atordoamento volta a bater asas (vy %.1f -> %.1f)", vy1, g_mouse.vy);
    /* bater num elo comum não atordoa */
    game_set_level(1);
    run(&idle, 2);
    g_mouse.x = 18; g_mouse.y = 48; g_mouse.vx = 80; g_mouse.vy = 0; g_mouse.grounded = 0; g_mouse.stun = 0;
    float s2 = 0;
    for (int i = 0; i < 25; i++) { step1(&idle, DT); if (g_mouse.stun > s2) s2 = g_mouse.stun; }
    CHECK(s2 == 0, "elo comum não atordoa (stun = %.3f)", s2);
}

static void test_walk_into_pit_plunges_and_respawns(void)
{
    game_init(3);
    g_mouse.x = 62; g_mouse.y = 200; g_mouse.state = S_ALIVE; g_mouse.balloons[0] = g_mouse.balloons[1] = 1;
    g_mouse.blink = 0;
    Input in = none(); in.dir = 1;
    int plunged = 0;
    for (int f = 0; f < 60 * 5 && !plunged; f++) { step1(&in, DT); if (g_mouse.state == S_PLUNGE) plunged = 1; }
    CHECK(plunged, "andar para o buraco deveria afundar na lava");
    Input idle = none();
    run(&idle, 60 * 4);
    CHECK(g_mouse.state == S_ALIVE, "deveria renascer (estado %d)", g_mouse.state);
}

static void test_pop_both_falls_crashes_respawns(void)
{
    game_init(4);
    Input idle = none();
    run(&idle, 60 * 2);
    game_pop_one();
    CHECK(g_mouse.state == S_ALIVE && g_mouse.blink > 1.0f, "1º balão: continua vivo e protegido");
    game_pop_one();
    CHECK(g_mouse.state == S_FALLING, "2º balão: deveria cair");
    int crashed = 0;
    for (int f = 0; f < 60 * 3 && !crashed; f++) { step1(&idle, DT); if (g_mouse.state == S_DOWN) crashed = 1; }
    CHECK(crashed, "deveria bater no chão");
    run(&idle, 60 * 2);
    CHECK(g_mouse.state == S_ALIVE && g_mouse.balloons[0] && g_mouse.balloons[1], "deveria renascer com 2 balões");
}

static void test_dash_uses_and_recharges(void)
{
    game_init(5);
    Input idle = none();
    run(&idle, 60 * 2);
    Input d = none(); d.dash = 1;
    step1(&d, DT);
    CHECK(g_mouse.dashUsed, "dash deveria estar gasto");
    float vx = g_mouse.vx;
    CHECK(vx > 150, "dash horizontal deveria ser rápido (vx=%.1f)", vx);
    run(&idle, 60 * 3);
    CHECK(!g_mouse.dashUsed, "dash deveria recarregar");
}

static void test_wraparound(void)
{
    game_init(6);
    g_mouse.x = -10; g_mouse.y = 100; g_mouse.vx = -60;
    g_mouse.balloons[0] = g_mouse.balloons[1] = 1; g_mouse.blink = 0;
    Input in = none(); in.dir = -1;
    int wrapped = 0;
    for (int f = 0; f < 120 && !wrapped; f++) { step1(&in, DT); if (g_mouse.x > 200) wrapped = 1; }
    CHECK(wrapped, "sair pela esquerda deveria reaparecer pela direita (x=%.1f)", g_mouse.x);
}


static void test_effects(void)
{
    /* estouro de balão: 8 partículas, cores do balão (8) ou branco (7), velocidade 30..70 */
    game_init(11);
    Input idle = none();
    run(&idle, 60 * 2);
    fx_clear();
    game_pop_one();
    CHECK(g_nfx == 8, "estouro deveria gerar 8 partículas (gerou %d)", g_nfx);
    int white = 0;
    for (int i = 0; i < g_nfx; i++) {
        const float sp = sqrtf(g_fx[i].vx * g_fx[i].vx + g_fx[i].vy * g_fx[i].vy);
        CHECK(sp >= 29.9f && sp <= 70.1f, "velocidade fora de 30..70: %.1f", sp);
        CHECK(g_fx[i].c == 8 || g_fx[i].c == 7, "cor inesperada %d", g_fx[i].c);
        if (g_fx[i].c == 7) white++;
    }
    CHECK(white == 2, "2 das 8 partículas deveriam ser brancas (são %d)", white);

    /* partículas expiram */
    run(&idle, 60);
    CHECK(g_nfx == 0, "partículas deveriam expirar em 1 s (restam %d)", g_nfx);

    /* bater asas solta 2 pozinhos */
    fx_clear();
    Input f = none(); f.flap = 1;
    step1(&f, DT);
    CHECK(g_nfx == 2, "bater asas deveria soltar 2 partículas (soltou %d)", g_nfx);

    /* nocaute: bate no chão -> 2 detritos que caem, quicam e somem */
    game_init(12);
    run(&idle, 60 * 2);
    game_pop_one(); game_pop_one();
    int saw = 0;
    for (int fr = 0; fr < 60 * 3; fr++) { step1(&idle, DT); if (g_ndebris == 2) saw = 1; }
    CHECK(saw, "bater no chão deveria soltar agulha e asa");
    run(&idle, 60 * 3);
    CHECK(g_ndebris == 0, "detritos deveriam sumir (restam %d)", g_ndebris);
    CHECK(g_nfx <= MAX_FX, "partículas acima do limite");

    /* anel de recarga: dash gasto -> recarrega sozinho em 1,5 s -> anel de 3 quadros */
    game_init(13);
    run(&idle, 60 * 2);
    Input d = none(); d.dash = 1;
    step1(&d, DT);
    CHECK(game_ring_frame(&g_mouse) == -1, "sem anel antes de recarregar");
    int frames[3] = { 0, 0, 0 };
    for (int fr = 0; fr < 60 * 4; fr++) { step1(&idle, DT); int k = game_ring_frame(&g_mouse); if (k >= 0) frames[k]++; }
    CHECK(frames[0] > 0 && frames[1] > 0 && frames[2] > 0, "anel deveria passar pelos 3 quadros (%d %d %d)", frames[0], frames[1], frames[2]);
    CHECK(game_ring_frame(&g_mouse) == -1, "anel deveria terminar");

    /* lava: respingo ao cair e bolhas enquanto afunda */
    game_init(14);
    g_mouse.x = 84; g_mouse.y = 205; g_mouse.blink = 0;
    fx_clear();
    int splash = 0;
    for (int fr = 0; fr < 60 * 2; fr++) { step1(&idle, DT); if (g_mouse.plopped && g_nfx >= 10) splash = 1; }
    CHECK(splash, "cair na lava deveria gerar respingo");
}

static void test_fuzz(void)
{
    for (unsigned seed = 1; seed <= 20; seed++) {
        game_init(seed * 7919u);
        unsigned s = seed * 2654435761u;
        for (int f = 0; f < 60 * 120; f++) {                 /* 2 min por semente */
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            Input in = game_make_input((s >> 3) & 1, (s >> 4) & 1, ((s >> 5) & 3) == 0, ((s >> 7) & 3) == 0,
                                       ((s >> 9) & 7) == 0, ((s >> 12) & 31) == 0);
            if (((s >> 17) & 1023) == 0) game_pop_one();
            step1(&in, DT);
            if (g_nfx < 0 || g_nfx > MAX_FX || g_ndebris < 0 || g_ndebris > MAX_DEBRIS) { CHECK(0, "efeitos fora do limite (seed %u frame %d)", seed, f); return; }
            const Mouse *m = &g_mouse;
            if (!isfinite(m->x) || !isfinite(m->y) || !isfinite(m->vx) || !isfinite(m->vy)) { CHECK(0, "NaN/inf (seed %u frame %d)", seed, f); return; }
            if (m->x < -20 || m->x > SCR_W + 20 || m->y < -20 || m->y > SCR_H + 40) { CHECK(0, "fora do mundo x=%.1f y=%.1f (seed %u frame %d)", m->x, m->y, seed, f); return; }
            if (m->state == S_ALIVE || m->state == S_FALLING) {   /* o corpo não pode ficar enterrado em tijolo */
                Rect r[3]; game_rects(m, 1, r);
                for (int i = 0; i < g_nsolids; i++) {
                    const Solid *sd = &g_solids[i];
                    if (sd->t != T_BRICK) continue;
                    float ix = fminf(m->x + r[0].ox + r[0].w, sd->x + sd->w) - fmaxf(m->x + r[0].ox, sd->x);
                    float iy = fminf(m->y + r[0].oy + r[0].h, sd->y + sd->h) - fmaxf(m->y + r[0].oy, sd->y);
                    if (ix > 1.0f && iy > 1.0f) { CHECK(0, "corpo enterrado no tijolo %d (ix=%.1f iy=%.1f seed %u frame %d)", i, ix, iy, seed, f); return; }
                }
            }
        }
    }
}

int main(void)
{
    test_gravity_and_landing();
    test_flap_rises_and_chain_pushes_down();
    test_side_hit_on_hanging_chain();
    test_lock_stuns();
    test_walk_into_pit_plunges_and_respawns();
    test_pop_both_falls_crashes_respawns();
    test_dash_uses_and_recharges();
    test_wraparound();
    test_effects();
    test_fuzz();
    printf(fails ? "%d teste(s) falharam\n" : "todos os testes passaram\n", fails);
    return fails ? 1 : 0;
}
