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

#define LEVEL_DX 32                                   /* a fase de 256 px do jogo web fica deslocada +32 no campo de 320 */
/* coloca o ratinho i no ar, com balões e sem proteção */
static void place(int i, float x, float y)
{
    Mouse *m = &g_mice[i];
    m->x = x + LEVEL_DX; m->y = y; m->vx = m->vy = 0; m->state = S_ALIVE; m->grounded = 0;   /* x em coordenadas da fase do jogo web */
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
    CHECK(g_npopups == 1, "deveria mostrar o número (%d)", g_npopups);
    CHECK(g_popups[0].mouse == 0 && g_popups[0].val == 1 && !g_popups[0].white && !g_popups[0].fixed,
          "popup do ponto: deveria mostrar a pontuação atual (1) em amarelo, em cima de quem pontuou (rato %d, valor %d)", g_popups[0].mouse, g_popups[0].val);
    g_mice[0].score = 7;                                  /* o segundo ponto mostra 8, não +1 */
    g_npopups = 0; g_mice[1].state = S_ALIVE; g_mice[1].lastAtk = 0; g_mice[1].lastAtkT = g_simT;
    drop_in_lava(1);
    CHECK(g_npopups == 1 && g_popups[0].val == 8, "popup deveria mostrar a pontuação atual (8), mostrou %d", g_npopups ? g_popups[0].val : -1);

    game_init(25); g_opts.bots = 1;                      /* acerto antigo (>8 s): ninguém pontua */
    g_simT = 20;
    g_mice[1].lastAtk = 0; g_mice[1].lastAtkT = 5;
    drop_in_lava(1);
    CHECK(g_mice[0].score == 0, "acerto antigo não conta (score=%d)", g_mice[0].score);

    game_init(26); g_opts.bots = 1;                      /* cair sozinho não dá ponto a ninguém */
    drop_in_lava(1);
    CHECK(g_mice[0].score == 0 && g_mice[1].score == 0, "queda sem atacante não pontua");
}

static void test_lives_popup(void)
{
    game_init(40); g_opts.bots = 1; g_opts.mode = MODE_LIVES;
    g_mice[1].lives = 3;
    drop_in_lava(1);
    CHECK(g_mice[1].lives == 2, "a queda custa 1 vida (%d)", g_mice[1].lives);
    CHECK(g_npopups == 1 && g_popups[0].mouse == 1 && g_popups[0].val == 2 && g_popups[0].white && g_popups[0].fixed,
          "popup de vidas: 2 em branco, parado onde o ratinho caiu (n=%d)", g_npopups);
    CHECK(g_popups[0].x == g_popups[0].x && g_popups[0].y > 0, "posição do popup de vidas");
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
    CHECK(g_mice[0].lives == 0 && !g_mice[0].out, "contador em zero: ainda no jogo (vidas=%d, out=%d)", g_mice[0].lives, g_mice[0].out);
    CHECK(g_popups[g_npopups - 1].val == 0 && g_popups[g_npopups - 1].white, "popup mostra 0 vidas restantes");
    for (int f = 0; f < 60 * 4 && g_mice[0].state != S_ALIVE; f++) steps(1);
    CHECK(g_mice[0].state == S_ALIVE && g_phase == PH_PLAY, "com vida zero ainda renasce e joga");
    place(0, 52, 205);
    for (int f = 0; f < 60 && g_mice[0].state != S_PLUNGE; f++) steps(1);
    CHECK(g_mice[0].lives == 0 && g_mice[0].out, "morrer com vida zero: eliminado");
    for (int f = 0; f < 60 * 5 && g_phase == PH_PLAY; f++) steps(1);
    CHECK(g_mice[0].state == S_OUT, "eliminado fica fora (estado %d)", g_mice[0].state);
    CHECK(g_phase == PH_OVER, "fim de partida (fase %d)", g_phase);
    CHECK(strcmp(g_over_title, "FIM DE PARTIDA") == 0, "título: %s", g_over_title);
    CHECK(strcmp(g_over_msg, "ROSA VENCEU!") == 0, "mensagem: %s", g_over_msg);

    game_init(30); g_opts.bots = 0;                      /* sozinho no modo vidas: acaba ao perder todas */
    g_opts.mode = MODE_LIVES; g_mice[0].lives = 0;
    place(0, 52, 205);
    for (int f = 0; f < 60 * 6 && g_phase == PH_PLAY; f++) steps(1);
    CHECK(g_phase == PH_OVER && strcmp(g_over_msg, "EMPATE!") == 0, "sozinho: %s", g_over_msg);
}


/* ---------- eventos de som ---------- */
static int sfx_count(int id) { int n = 0; for (int i = 0; i < g_nsfx; i++) if (g_sfx[i].id == id) n++; return n; }
static int sfx_arg(int id) { for (int i = 0; i < g_nsfx; i++) if (g_sfx[i].id == id) return g_sfx[i].arg; return -1; }

static void test_sfx_human_vs_bot(void)
{
    game_init(41); g_opts.bots = 1;
    place(0, 120, 100); place(1, 60, 100);
    g_nsfx = 0;
    Input pads[GAME_MAX_PADS] = {{0}};
    pads[0].flap = 1;
    game_step(pads, DT);
    CHECK(sfx_count(SFX_FLAP) == 1, "só o humano bate asas com som (%d)", sfx_count(SFX_FLAP));
    pads[0].dash = 1; pads[0].flap = 0;
    g_nsfx = 0;
    game_step(pads, DT);
    CHECK(sfx_count(SFX_DASH) == 1, "dash do humano soa");

    game_init(42); g_opts.bots = 1;                      /* bot vs bot: sem som de asas/dash/pouso */
    g_mice[0].ctl = -1;
    place(0, 120, 190); place(1, 60, 190);
    g_nsfx = 0;
    for (int f = 0; f < 120; f++) game_step(pads, DT);
    CHECK(sfx_count(SFX_FLAP) == 0 && sfx_count(SFX_DASH) == 0 && sfx_count(SFX_LAND) == 0, "bots não devem fazer som de asas/dash/pouso");
}

static void test_sfx_combat_and_points(void)
{
    game_init(43); g_opts.bots = 1;
    place(0, 120, 40); place(1, 125, 52);
    g_nsfx = 0;
    steps(1);
    CHECK(sfx_count(SFX_POP) == 1, "estouro deveria soar (%d)", sfx_count(SFX_POP));

    game_init(44); g_opts.bots = 1;                      /* ponto de humano soa; ponto de bot não */
    g_mice[0].ctl = -1; g_mice[1].ctl = 1;
    g_mice[0].lastAtk = -1;
    g_mice[1].lastAtk = 0; g_mice[1].lastAtkT = g_simT;
    g_nsfx = 0;
    place(1, 52, 205);
    for (int f = 0; f < 60 && g_mice[1].state != S_PLUNGE; f++) steps(1);
    CHECK(g_mice[0].score == 1 && sfx_count(SFX_POINT) == 0, "ponto de bot é silencioso (%d)", sfx_count(SFX_POINT));
    CHECK(sfx_count(SFX_POP) == 1 && sfx_count(SFX_PLUNGE_FALL) == 1, "lava: estouro e assobio da queda");

    game_init(45); g_opts.bots = 1;
    g_mice[1].lastAtk = 0; g_mice[1].lastAtkT = g_simT;
    g_mice[1].ctl = 1;
    g_nsfx = 0;
    place(1, 52, 205);
    for (int f = 0; f < 60 && g_mice[1].state != S_PLUNGE; f++) steps(1);
    CHECK(sfx_count(SFX_POINT) == 1, "ponto de humano soa (%d)", sfx_count(SFX_POINT));
    for (int f = 0; f < 60 && !g_mice[1].plopped; f++) steps(1);
    CHECK(sfx_count(SFX_PLOP) == 1, "mergulho na lava: plop (%d)", sfx_count(SFX_PLOP));
}

static void fall_onto(float x, float y)
{
    game_init(46); g_opts.bots = 0;
    Mouse *m = &g_mice[0];
    place(0, x, y);
    m->balloons[0] = m->balloons[1] = 0; m->state = S_FALLING;
    g_nsfx = 0;
}

static void test_sfx_slaps(void)
{
    fall_onto(80, 150);                                   /* tijolo (72..112, y=208) */
    int slap = 0, soft = 0;
    for (int f = 0; f < 60 * 4 && g_mice[0].state != S_DOWN; f++) { steps(1); slap += sfx_count(SFX_SLAP); soft += sfx_count(SFX_SLAP_SOFT); g_nsfx = 0; }
    CHECK(g_mice[0].state == S_DOWN && slap == 1 && soft == 0, "tijolo: tapa normal (estado %d, %d/%d)", g_mice[0].state, slap, soft);

    fall_onto(120, 150);                                  /* gosma (112..144, y=208): quica e acaba abafado */
    slap = soft = 0;
    int boing = 0;
    for (int f = 0; f < 60 * 8 && g_mice[0].state != S_DOWN; f++) { steps(1); slap += sfx_count(SFX_SLAP); soft += sfx_count(SFX_SLAP_SOFT); boing += sfx_count(SFX_BOING); g_nsfx = 0; }
    CHECK(g_mice[0].state == S_DOWN && soft == 1 && slap == 0, "gosma: tapa abafado (estado %d, %d/%d)", g_mice[0].state, slap, soft);
    CHECK(boing >= 1, "gosma: quique com boing (%d)", boing);
}

static void test_sfx_match_flow(void)
{
    game_init(47); g_opts.bots = 1;
    g_matchT = 3.5f;
    g_nsfx = 0;
    int ticks = 0, first_arg = -1, alarm = 0;
    for (int f = 0; f < 60 * 4 && g_phase == PH_PLAY; f++) {
        steps(1);
        const int n = sfx_count(SFX_TICK);
        if (n && first_arg < 0) first_arg = sfx_arg(SFX_TICK);
        ticks += n; alarm += sfx_count(SFX_ALARM);
        g_nsfx = 0;
    }
    CHECK(ticks == 3, "tique a cada segundo entre 3 e 1 (%d)", ticks);
    CHECK(first_arg == 1, "o 1º tique (3 s) alterna com o agudo = arg %d (3 %% 2 = 1)", first_arg);
    CHECK(alarm == 1, "alarme ao fim do tempo (%d)", alarm);

    game_init(48); g_opts.bots = 1;                      /* modo vidas: vitória do humano soa WIN; derrota LOSE */
    g_opts.mode = MODE_LIVES; g_mice[1].lives = 0;
    g_nsfx = 0;
    g_mice[1].ctl = 1;                                    /* pad parado na lava: o bot voaria para fora */
    place(1, 52, 205);
    int win = 0, lose = 0;
    for (int f = 0; f < 60 * 6 && g_phase == PH_PLAY; f++) { steps(1); win += sfx_count(SFX_WIN); lose += sfx_count(SFX_LOSE); g_nsfx = 0; }
    CHECK(g_phase == PH_OVER && win == 1 && lose == 0, "humano vence: fanfarra (%d/%d, fase %d)", win, lose, g_phase);

    game_init(49); g_opts.bots = 1;
    g_opts.mode = MODE_LIVES; g_mice[0].lives = 0;
    place(0, 52, 205);
    win = lose = 0;
    for (int f = 0; f < 60 * 6 && g_phase == PH_PLAY; f++) { steps(1); win += sfx_count(SFX_WIN); lose += sfx_count(SFX_LOSE); g_nsfx = 0; }
    CHECK(g_phase == PH_OVER && win == 0 && lose == 1, "humano perde: derrota (%d/%d)", win, lose);
}

static void test_sfx_menu(void)
{
    game_init(50);
    game_to_title();
    g_nsfx = 0;
    game_menu_move(+1);
    CHECK(sfx_count(SFX_MENU_MOVE) == 1, "mover no menu soa");
    g_menu_row = 0; g_opts.bots = 1; g_nsfx = 0;
    game_menu_change(+1);
    CHECK(sfx_count(SFX_MENU_PLAYERS) == 1 && sfx_arg(SFX_MENU_PLAYERS) == 3, "jogadores: som com n=3 (arg %d)", sfx_arg(SFX_MENU_PLAYERS));
    g_nsfx = 0; g_menu_row = 0; g_opts.bots = 3;
    game_menu_change(+1);
    CHECK(g_nsfx == 0, "no limite do menu não soa");
    g_menu_row = 1; game_menu_change(+1);
    CHECK(sfx_count(SFX_MENU_MODE) == 1, "modo soa");
    g_nsfx = 0; game_toggle_join(0);                      /* o pad 0 já controla a vaga 0: sai primeiro */
    CHECK(sfx_count(SFX_LEAVE) == 1, "sair soa");
    g_nsfx = 0; game_toggle_join(0);
    CHECK(sfx_count(SFX_JOIN) == 1, "entrar soa");
    game_start(0); g_nsfx = 0;
    game_handle_start(0);
    CHECK(sfx_count(SFX_PAUSE) == 1, "pausa soa");
    g_nsfx = 0; game_handle_start(0);
    CHECK(sfx_count(SFX_RESUME) == 1, "continuar soa");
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
    game_menu_move(+1); game_menu_move(+1); game_menu_move(+1); game_menu_move(+1); game_menu_move(+1);
    CHECK(g_menu_row == 3, "linha limitada a 3 (%d)", g_menu_row);
    {   /* linha da fase: troca de fase refaz o cenário e fica entre 0 e 1 */
        const int n0 = g_nsolids, np0 = g_npits, ns0 = game_spawn_count();
        CHECK(g_opts.level == 0 && np0 == 2 && ns0 == 7, "fase 1: 2 buracos e 7 pontos de nascimento (%d, %d)", np0, ns0);
        game_menu_change(+1);
        CHECK(g_nsolids < MAX_SOLIDS, "fase 2 cabe na tabela de sólidos (%d de %d)", g_nsolids, MAX_SOLIDS);
        CHECK(g_opts.level == 1 && g_npits == 0 && game_spawn_count() == 4 && g_nsolids != n0, "fase 2: sem lava, 4 pontos de nascimento (%d, %d)", g_npits, game_spawn_count());
        for (int i = 0; i < game_spawn_count(); i++) {          /* cada ponto de nascimento fica sobre uma plataforma e dentro da tela */
            float x, y; game_spawn_get(i, &x, &y);
            CHECK(x >= 0 && x + 8 <= 320 && y > 0 && y < 200, "ponto de nascimento %d na tela (%.0f, %.0f)", i, x, y);
        }
        {   /* ondas nas correntes: teto <-> pendurada */
            Solid *top = NULL, *bot = NULL, *ceil_c = NULL, *far_ceil = NULL, *colTop = NULL, *colBot = NULL;
            for (int i = 0; i < g_nsolids; i++) {
                Solid *c = &g_solids[i];
                if (c->t != T_CHAIN) continue;
                if (c->x == 40 && c->y == 8) top = c;
                if (c->x == 40 && c->y == 80) bot = c;
                if (c->x == 40 && c->y == 0) ceil_c = c;
                if (c->x == 200 && c->y == 0) far_ceil = c;
                if (c->x == 88 && c->y == 8) colTop = c;
                if (c->x == 88 && c->y == 32) colBot = c;
            }
            CHECK(top && bot && ceil_c && far_ceil && colTop && colBot, "correntes da fase 2 encontradas");
            g_clock = 10.0f;
            game_chain_wave(bot, bot->x + 4, 100);              /* bateu na ponta de baixo da coluna 5: o mouse está à direita */
            CHECK(ceil_c->hit_on, "batida na pendurada balança o teto ligado a ela");
            CHECK(!far_ceil->hit_on, "o teto longe da batida não mexe");
            CHECK(top->hit_on && bot->hit_on && top->hit_dir == -1 && bot->hit_dir == -1, "a coluna balança para longe do ratinho (dir %d)", bot->hit_dir);
            CHECK(bot->hit_t0 < top->hit_t0, "a onda sai do ponto batido e sobe (%.3f < %.3f)", bot->hit_t0, top->hit_t0);
            CHECK(bot->hit_amp > top->hit_amp, "os elos de baixo balançam mais (%.2f > %.2f)", bot->hit_amp, top->hit_amp);
            int moved = 0;
            for (float t = 10.0f; t < 11.0f; t += 0.01f) { g_clock = t; if (game_chain_dx(bot) != 0) moved = 1; }
            CHECK(moved && game_chain_dy(bot) == 0 && game_chain_dx(ceil_c) == 0, "pendurada só balança de lado, teto só sobe e desce");
            for (int i = 0; i < g_nsolids; i++) g_solids[i].hit_on = 0;
            g_clock = 20.0f;
            game_chain_wave(ceil_c, 68, 68);                     /* bateu no teto entre as colunas 5 (x=40) e 11 (x=88), a 24 px de cada uma */
            CHECK(top->hit_on && bot->hit_on && colTop->hit_on && top->hit_dir == -1 && colTop->hit_dir == 1, "batida no teto balança as colunas ligadas, cada uma para longe do ratinho (%d, %d)", top->hit_dir, colTop->hit_dir);
            CHECK(top->hit_t0 < bot->hit_t0, "a onda desce pela coluna (%.3f < %.3f)", top->hit_t0, bot->hit_t0);
            CHECK(colTop->hit_t0 < colBot->hit_t0, "a coluna curta também (%.3f < %.3f)", colTop->hit_t0, colBot->hit_t0);
            for (int i = 0; i < g_nsolids; i++) g_solids[i].hit_on = 0;
        }
        game_menu_change(+1);
        CHECK(g_opts.level == 1, "fase limitada a 2 (%d)", g_opts.level);
        game_menu_change(-1);
        CHECK(g_opts.level == 0 && g_nsolids == n0 && g_npits == 2, "volta para a fase 1");
    }
    game_menu_move(-1);
    CHECK(g_menu_row == 2, "de volta à linha do tempo (%d)", g_menu_row);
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
    test_lives_popup();
    test_time_end_and_restart();
    test_lives_mode();
    test_menu();
    test_sfx_human_vs_bot();
    test_sfx_combat_and_points();
    test_sfx_slaps();
    test_sfx_match_flow();
    test_sfx_menu();
    test_bots_stats();
    test_fuzz_multi();
    printf(fails ? "%d teste(s) de jogabilidade falharam\n" : "jogabilidade: todos os testes passaram\n", fails);
    return fails ? 1 : 0;
}
