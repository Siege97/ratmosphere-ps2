/* Testes da jogabilidade: bots, combate, pontuação, modos de jogo e menu (game.c). Rode com tests/run.sh */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/game.h"
#include "../src/effects.h"

#define DT (1.0f / 60.0f)
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FALHOU: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static Input idle_pads[GAME_MAX_PADS];
static void steps(int n) { for (int i = 0; i < n; i++) game_step(idle_pads, DT); }

/* coloca o ratinho i no ar, com balões e sem proteção */
static void place(int i, float x, float y)
{
    Mouse *m = &g_mice[i];
    m->x = x; m->y = y; m->vx = m->vy = 0; m->state = S_ALIVE; m->grounded = 0;
    m->balloons[0] = m->balloons[1] = 1; m->blink = 0; m->stabCd = 0; m->cen = 0;
}
static int nballoons(int i) { return g_mice[i].balloons[0] + g_mice[i].balloons[1]; }

static void test_combat_pops_balloon(void)
{
    game_init(21); g_opts.bots = 1;
    place(0, 120, 40); place(1, 125, 52);        /* os pés do 0 ficam na altura dos balões do 1 */
    g_mice[0].facing = 1;
    steps(1);
    CHECK(nballoons(1) == 1, "o alvo deveria ter perdido 1 balão (tem %d)", nballoons(1));
    CHECK(g_mice[1].lastAtk == 0, "lastAtk deveria ser o ratinho 0 (é %d)", g_mice[1].lastAtk);
    CHECK(g_mice[0].stabCd > 0.3f, "o atacante deveria ficar em recarga (stabCd=%.2f)", g_mice[0].stabCd);
    CHECK(g_mice[1].blink > 1.0f, "o alvo deveria ficar protegido após perder um balão");
    steps(5);
    CHECK(nballoons(1) == 1, "recarga: não deveria estourar o 2º balão tão cedo");
}

static void test_combat_respects_protection(void)
{
    game_init(22); g_opts.bots = 1;
    place(0, 120, 40); place(1, 125, 52);
    g_mice[1].blink = 1.0f;                       /* recém-nascido: imune */
    steps(1);
    CHECK(nballoons(1) == 2, "protegido não pode perder balão (tem %d)", nballoons(1));
}

static void test_body_bounce(void)
{
    game_init(23); g_opts.bots = 1;
    place(0, 100, 40); place(1, 104, 40);
    steps(1);
    CHECK(g_mice[0].vx < 0 && g_mice[1].vx > 0, "deveriam se afastar (vx0=%.1f vx1=%.1f)", g_mice[0].vx, g_mice[1].vx);
    CHECK(g_mice[0].bumpCd > 0, "deveria registrar a batida");
}

static void drop_in_lava(int i)
{
    g_mice[i].ctl = i;                                 /* pad parado: o bot não voa para fora da lava */
    place(i, 52, 205);
    for (int f = 0; f < 60 && g_mice[i].state != S_PLUNGE; f++) steps(1);
}

static void test_time_scoring(void)
{
    game_init(24); g_opts.bots = 1;
    place(0, 120, 20);
    g_mice[1].lastAtk = 0; g_mice[1].lastAtkT = g_simT;
    drop_in_lava(1);
    CHECK(g_mice[1].state == S_PLUNGE, "o alvo deveria cair na lava");
    CHECK(g_mice[0].score == 1, "quem acertou por último deveria pontuar (score=%d)", g_mice[0].score);
    CHECK(g_npopups == 1, "deveria mostrar o +1 (%d)", g_npopups);

    game_init(25); g_opts.bots = 1;                      /* acerto antigo (>8 s): ninguém pontua */
    g_simT = 20;
    g_mice[1].lastAtk = 0; g_mice[1].lastAtkT = 5;
    drop_in_lava(1);
    CHECK(g_mice[0].score == 0, "acerto antigo não conta (score=%d)", g_mice[0].score);

    game_init(26); g_opts.bots = 1;                      /* cair sozinho não dá ponto a ninguém */
    drop_in_lava(1);
    CHECK(g_mice[0].score == 0 && g_mice[1].score == 0, "queda sem atacante não pontua");
}

static void test_time_end_and_restart(void)
{
    game_init(27); g_opts.bots = 1;
    g_mice[1].score = 2; g_mice[0].score = 1;
    g_matchT = 0.5f;
    steps(40);
    CHECK(g_phase == PH_OVER, "deveria acabar o tempo (fase %d)", g_phase);
    CHECK(strcmp(g_over_title, "TEMPO ESGOTADO") == 0, "título: %s", g_over_title);
    CHECK(strcmp(g_over_msg, "ROSA VENCEU!") == 0, "mensagem: %s", g_over_msg);
    CHECK(g_nresults == 2 && g_results[0].look == 1 && g_results[0].val == 2, "ranking: %d primeiro", g_results[0].look);
    CHECK(g_results[1].me == 1 && g_results[0].me == 0, "marca o humano no ranking");
    game_handle_start(-1);
    CHECK(g_phase == PH_OVER, "Start logo após o fim não reinicia");
    game_idle(1.0f);
    game_handle_start(-1);
    CHECK(g_phase == PH_PLAY && g_mice[0].score == 0 && g_mice[1].score == 0, "reinicia zerado (fase %d)", g_phase);
    CHECK(g_matchT == 300.0f, "tempo recarregado (%.1f)", g_matchT);

    game_init(28); g_opts.bots = 1;                      /* empate */
    g_mice[0].score = g_mice[1].score = 3; g_matchT = 0.1f;
    steps(10);
    CHECK(strcmp(g_over_msg, "EMPATE!") == 0, "empate: %s", g_over_msg);
}

static void test_lives_mode(void)
{
    game_init(29); g_opts.bots = 1;
    g_menu_row = 1; game_menu_change(1);
    CHECK(g_opts.mode == MODE_LIVES && g_mice[0].lives == 3, "modo vidas com 3 vidas");
    g_mice[0].lives = 2;
    place(0, 52, 205);
    for (int f = 0; f < 60 && g_mice[0].state != S_PLUNGE; f++) steps(1);
    CHECK(g_mice[0].lives == 1 && !g_mice[0].out, "perdeu uma vida (vidas=%d)", g_mice[0].lives);
    for (int f = 0; f < 60 * 4 && g_mice[0].state != S_ALIVE; f++) steps(1);
    CHECK(g_mice[0].state == S_ALIVE && g_phase == PH_PLAY, "renasce enquanto tem vida");
    place(0, 52, 205);
    for (int f = 0; f < 60 && g_mice[0].state != S_PLUNGE; f++) steps(1);
    CHECK(g_mice[0].lives == 0 && g_mice[0].out, "sem vidas: eliminado");
    for (int f = 0; f < 60 * 5 && g_phase == PH_PLAY; f++) steps(1);
    CHECK(g_mice[0].state == S_OUT, "eliminado fica fora (estado %d)", g_mice[0].state);
    CHECK(g_phase == PH_OVER, "fim de partida (fase %d)", g_phase);
    CHECK(strcmp(g_over_title, "FIM DE PARTIDA") == 0, "título: %s", g_over_title);
    CHECK(strcmp(g_over_msg, "ROSA VENCEU!") == 0, "mensagem: %s", g_over_msg);

    game_init(30); g_opts.bots = 0;                      /* sozinho no modo vidas: acaba ao perder todas */
    g_opts.mode = MODE_LIVES; g_mice[0].lives = 1;
    place(0, 52, 205);
    for (int f = 0; f < 60 * 6 && g_phase == PH_PLAY; f++) steps(1);
    CHECK(g_phase == PH_OVER && strcmp(g_over_msg, "EMPATE!") == 0, "sozinho: %s", g_over_msg);
}

static void test_menu(void)
{
    game_init(31);
    game_to_title();
    CHECK(g_phase == PH_TITLE, "deveria estar na tela inicial");
    g_opts.bots = 1;
    game_toggle_join(1);                                  /* pad 1 entra na vaga 1 */
    CHECK(g_mice[1].ctl == 1 && game_pad_slot(1) == 1, "pad 1 deveria controlar a vaga 1");
    game_toggle_join(2);
    CHECK(g_mice[2].ctl == 2 && g_opts.bots == 2, "pad 2 entra na vaga 2 e aumenta os bots (%d)", g_opts.bots);
    g_menu_row = 0;
    game_menu_change(-1);
    CHECK(g_opts.bots == 2, "não dá para tirar ratinhos que têm humano (bots=%d)", g_opts.bots);
    game_toggle_join(2);
    CHECK(g_mice[2].ctl == -1, "pad 2 sai");
    game_menu_change(-1);
    CHECK(g_opts.bots == 1, "agora dá para reduzir (bots=%d)", g_opts.bots);
    game_menu_change(+1); game_menu_change(+1); game_menu_change(+1);
    CHECK(g_opts.bots == 3, "máximo de 4 ratinhos (bots=%d)", g_opts.bots);
    game_menu_move(+1); game_menu_move(+1); game_menu_move(+1);
    CHECK(g_menu_row == 2, "linha limitada a 2 (%d)", g_menu_row);
    game_menu_change(-1);
    CHECK(g_opts.minutes == 3, "tempo 5 -> 3 (%d)", g_opts.minutes);
    game_menu_change(+1); game_menu_change(+1);
    CHECK(g_opts.minutes == 5, "tempo limitado em 5 (%d)", g_opts.minutes);
    game_menu_move(-1);
    game_menu_change(+1);
    CHECK(g_opts.mode == MODE_LIVES, "alterna para vidas");
    game_menu_move(+1);
    game_menu_change(+1);
    CHECK(g_opts.lives == 5, "vidas 3 -> 5 (%d)", g_opts.lives);

    g_mice[0].ctl = g_mice[1].ctl = g_mice[2].ctl = g_mice[3].ctl = -1;    /* ninguém humano: Start dá o controle a quem apertou */
    game_handle_start(3);
    CHECK(g_phase == PH_PLAY && g_mice[0].ctl == 3, "Start inicia e dá o ratinho 1 ao pad %d", g_mice[0].ctl);
    game_handle_start(0);
    CHECK(g_phase == PH_PAUSED, "Start pausa");
    Input before[GAME_MAX_PADS] = {{0}};
    const float t0 = g_clock;
    game_step(before, DT);
    CHECK(g_clock == t0, "pausado não avança o relógio");
    game_handle_start(0);
    CHECK(g_phase == PH_PLAY, "Start continua");
}

static void test_bots_stats(void)
{
    long total_score = 0;
    for (unsigned seed = 1; seed <= 6; seed++) {
        game_init(seed * 104729u);
        g_opts.bots = 3; g_opts.minutes = 2;
        g_mice[0].ctl = -1;                               /* só bots */
        g_phase = PH_TITLE; g_mice[0].ctl = -1;
        game_start(0);
        g_mice[0].ctl = -1;                               /* o humano vira bot de novo: partida 100% de bots */
        for (int f = 0; f < 60 * 125 && g_phase == PH_PLAY; f++) {
            game_step(idle_pads, DT);
            for (int i = 0; i < 4; i++) {
                const Mouse *m = &g_mice[i];
                if (!isfinite(m->x) || !isfinite(m->y) || !isfinite(m->vx) || !isfinite(m->vy)) { CHECK(0, "NaN (seed %u rato %d)", seed, i); return; }
                if (m->x < -20 || m->x > SCR_W + 20 || m->y < -20 || m->y > SCR_H + 40) { CHECK(0, "fora do mundo (seed %u rato %d x=%.1f y=%.1f)", seed, i, m->x, m->y); return; }
            }
            if (g_nfx > MAX_FX || g_ndebris > MAX_DEBRIS) { CHECK(0, "efeitos fora do limite"); return; }
        }
        CHECK(g_phase == PH_OVER, "partida de bots deveria acabar (seed %u fase %d t=%.1f)", seed, g_phase, g_matchT);
        for (int i = 0; i < g_nresults; i++) total_score += g_results[i].val;
        for (int i = 1; i < g_nresults; i++) CHECK(g_results[i - 1].val >= g_results[i].val, "ranking fora de ordem");
    }
    CHECK(total_score > 0, "os bots deveriam conseguir pontuar em 12 min de jogo (total=%ld)", total_score);
    printf("bots: %ld pontos em 6 partidas de 2 min (4 bots)\n", total_score);
}

static void test_fuzz_multi(void)
{
    for (unsigned seed = 1; seed <= 8; seed++) {
        game_init(seed * 6151u);
        g_opts.bots = 3; g_opts.mode = (seed & 1) ? MODE_LIVES : MODE_TIME; g_opts.lives = 9;
        g_phase = PH_TITLE; game_start(0);
        unsigned s = seed * 2654435761u;
        for (int f = 0; f < 60 * 120 && g_phase == PH_PLAY; f++) {
            Input pads[GAME_MAX_PADS] = {{0}};
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            pads[0] = game_make_input((s >> 3) & 1, (s >> 4) & 1, ((s >> 5) & 3) == 0, ((s >> 7) & 3) == 0, ((s >> 9) & 7) == 0, ((s >> 12) & 31) == 0);
            game_step(pads, DT);
            for (int i = 0; i < 4; i++) {
                const Mouse *m = &g_mice[i];
                if (!isfinite(m->x) || !isfinite(m->y) || !isfinite(m->vx) || !isfinite(m->vy)) { CHECK(0, "NaN (seed %u rato %d)", seed, i); return; }
                if (m->state == S_OUT) continue;
                if (m->x < -20 || m->x > SCR_W + 20 || m->y < -20 || m->y > SCR_H + 40) { CHECK(0, "fora do mundo (seed %u rato %d x=%.1f y=%.1f)", seed, i, m->x, m->y); return; }
                if (m->lives < 0 || m->score < 0) { CHECK(0, "contadores negativos"); return; }
            }
        }
    }
}

int main(void)
{
    test_combat_pops_balloon();
    test_combat_respects_protection();
    test_body_bounce();
    test_time_scoring();
    test_time_end_and_restart();
    test_lives_mode();
    test_menu();
    test_bots_stats();
    test_fuzz_multi();
    printf(fails ? "%d teste(s) de jogabilidade falharam\n" : "jogabilidade: todos os testes passaram\n", fails);
    return fails ? 1 : 0;
}
