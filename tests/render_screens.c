/*
 * Roda o main.c de verdade (renomeado para game_main) sobre o GS por software e salva capturas de tela em PNG:
 * menu, partida, pausa, contagem final e fim de partida, nos dois modos. Uso: render_screens <pasta de saída>
 * Também confere o uso de VRAM das texturas e que os desenhos realmente aparecem (pixels diferentes do fundo).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "softgs/softgs.h"
#include "../src/game.h"

extern int game_main(void);
extern int softgs_display_w, softgs_start_x;
static const char *outdir = ".";
static int scenario = 0;          /* 0 = modo tempo (2 pads), 1 = modo vidas, 2 = multitap na porta 1, 3 = multitap na porta 2, 4 = multitap sem módulo */
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FALHOU: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static void shot(const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%d_%s.png", outdir, scenario, name);
    softgs_dump_png(path);
}

/* roteiro dos controles: cada botão é pressionado por 1 quadro (como um toque) */
static u16 script(int f, int port, int slot)
{
    if (scenario >= 2) {                                         /* multitap: cada controle físico aperta Select em quadros diferentes */
        if (f == 20 && port == 0 && slot == 2) return PAD_SELECT;
        if (f == 24 && port == 0 && slot == 1) return PAD_SELECT;
        if (f == 28 && port == 1 && slot == 0) return PAD_SELECT;
        if (f == 32 && port == 0 && slot == 0) return PAD_SELECT;
        if (f == 36 && port == 1 && slot == 1) return PAD_SELECT;
        if (f == 40 && port == 1 && slot == 2) return PAD_SELECT;
        return 0;
    }
    if (slot) return 0;
    if (scenario == 0) {
        if (port == 0) {
            if (f == 30) return PAD_SELECT;                      /* pad 1 entra */
            if (f == 80) return PAD_START;                       /* inicia */
            if (f == 300) return PAD_START;                      /* pausa */
            if (f == 306) return PAD_START;                      /* continua */
            if (f >= 90 && f < 500) {                            /* joga: anda para a direita batendo asas */
                u16 b = (f / 70) % 2 ? PAD_RIGHT : PAD_LEFT;
                if (f % 9 == 0) b |= PAD_CROSS;
                if (f % 97 == 0) b |= PAD_SQUARE;
                return b;
            }
        }
        if (port == 1 && f == 40) return PAD_SELECT;             /* pad 2 entra */
    } else {
        if (port == 0) {
            if (f == 20) return PAD_DOWN;                        /* linha: modo */
            if (f == 24) return PAD_RIGHT;                       /* modo vidas */
            if (f == 28) return PAD_DOWN;                        /* linha: vidas */
            if (f == 32) return PAD_RIGHT;                       /* 5 vidas */
            if (f == 36) return PAD_SELECT;                      /* pad 1 entra */
            if (f == 40) return PAD_START;
            if (f >= 50 && f < 400) return (f % 8 == 0 ? PAD_CROSS : 0) | PAD_RIGHT;
        }
    }
    return 0;
}

static void on_frame(int f)
{
    if (scenario >= 2) {
        if (f == 60) {
            shot("title_multitap");
            if (scenario == 2) {          /* tap na porta 1: prioridade (0,0) (1,0) (0,1) (0,2); Select em (0,2),(0,1),(1,0),(0,0) => jogadores 3,2,1,0 */
                CHECK(g_mice[0].ctl == 3 && g_mice[1].ctl == 2 && g_mice[2].ctl == 1 && g_mice[3].ctl == 0,
                      "multitap porta 1: jogadores (%d,%d,%d,%d), esperado (3,2,1,0)", g_mice[0].ctl, g_mice[1].ctl, g_mice[2].ctl, g_mice[3].ctl);
                CHECK(game_nactive() == 4, "4 jogadores ativos (%d)", game_nactive());
            } else if (scenario == 3) {   /* tap na porta 2: prioridade (0,0) (1,0) (1,1) (1,2); (1,3) fica sem vaga */
                CHECK(g_mice[0].ctl == 1 && g_mice[1].ctl == 0 && g_mice[2].ctl == 2 && g_mice[3].ctl == 3 && game_nactive() == 4,
                      "multitap porta 2: jogadores (%d,%d,%d,%d), esperado (1,0,2,3)", g_mice[0].ctl, g_mice[1].ctl, g_mice[2].ctl, g_mice[3].ctl);
            } else {                      /* sem MTAPMAN: só as duas portas funcionam */
                CHECK(g_mice[0].ctl == 1 && g_mice[1].ctl == 0 && game_nactive() == 2,
                      "sem multitap: jogadores (%d,%d) ativos %d, esperado (1,0) e 2", g_mice[0].ctl, g_mice[1].ctl, game_nactive());
            }
        }
        if (f == 62 && scenario == 2) {   /* se o controle da porta 2 cair, os outros continuam nos mesmos jogadores */
            softgs_present[1][0] = 0;
        }
        if (f == 64) {
            if (scenario == 2) CHECK(g_mice[2].ctl == 1 && g_mice[0].ctl == 3, "desconectar um controle não pode trocar os outros de jogador");
            exit(0);
        }
        return;
    }
    if (scenario == 0) {
        if (f == 20) shot("title");
        if (f == 70) { shot("title_joined"); CHECK(g_mice[0].ctl == 0 && g_mice[1].ctl == 1, "pads deveriam controlar as vagas 0 e 1"); }
        if (f == 85) CHECK(g_phase == PH_PLAY, "Start deveria iniciar a partida (fase %d)", g_phase);
        if (f == 200) shot("play");
        if (f == 201) {                                           /* um ponto (amarelo, ^) e uma vida restante (branco, v) para conferir as setas */
            g_npopups = 0;
            g_popups[g_npopups++] = (Popup){ .mouse = 0, .t = 0.2f, .val = 12, .white = 0, .fixed = 0 };
            g_popups[g_npopups++] = (Popup){ .mouse = 1, .t = 0.2f, .val = 3, .white = 1, .fixed = 1, .x = 150, .y = 150 };
        }
        if (f == 202) shot("popups");
        if (f == 302) { shot("paused"); CHECK(g_phase == PH_PAUSED, "deveria pausar"); }
        if (f == 308) CHECK(g_phase == PH_PLAY, "deveria continuar");
        if (f == 400) { g_matchT = 5.6f; }
        if (f == 410) shot("countdown");
        if (f == 440) { g_mice[0].score = 3; g_mice[1].score = 1; g_matchT = 0.05f; }
        if (f == 460) { shot("over"); CHECK(g_phase == PH_OVER, "deveria terminar (fase %d)", g_phase); exit(0); }
    } else {
        if (f == 22) shot("title_row2");
        if (f == 60) { CHECK(g_opts.mode == MODE_LIVES && g_opts.lives == 5, "menu: modo vidas com 5 vidas (%d,%d)", g_opts.mode, g_opts.lives); }
        if (f == 200) { g_mice[0].lives = 2; g_mice[1].lives = 4; }
        if (f == 210) shot("lives_play");
        if (f == 212) { g_mice[0].lives = 0; g_mice[0].state = S_ALIVE; g_mice[0].balloons[0] = g_mice[0].balloons[1] = 1; g_mice[0].vy = 0; g_mice[0].blink = 0; }                              /* vida zero: pisca em vermelho devagar (1,5 Hz, 50%) */
        if (f >= 214 && f <= 274 && (f - 214) % 12 == 0) { char nm[16]; snprintf(nm, sizeof nm, "zero_%d", (f - 214) / 12); shot(nm); }
        if (f >= 214 && f < 280) {                                      /* piscada: número do HUD vermelho na fase ligada; ratinho com 50% de vermelho */
            static int on_hud, off_hud, on_body, off_body, alive_on;
            u8 px[3];
            int red = 0, mix = 0;
            for (int y = 24; y < 29; y++) for (int x = 24; x < 27; x++) if (softgs_pixel(x, y, px) && px[0] == 255 && px[1] == 0 && px[2] == 77) red++;
            const int bx = (int)g_mice[0].x - 6, by = (int)g_mice[0].y + 8 - 8;
            for (int y = by; y < by + 24; y++) for (int x = bx; x < bx + 24; x++)
                if (softgs_pixel(x, y, px) && abs(px[0] - 148) < 4 && abs(px[1] - 86) < 4 && abs(px[2] - 166) < 4) mix++;
            if (red > 3) { on_hud++; if (g_mice[0].state == S_ALIVE && !(g_mice[0].blink > 0 && ((int)floorf(g_mice[0].blink * 16)) % 2 == 0)) { alive_on++; if (mix > 6) on_body++; } } else { off_hud++; if (mix > 0) off_body++; }
            if (f == 279) {
                CHECK(on_hud > 20 && off_hud > 20, "piscada de vida zero: o HUD deveria alternar (ligado %d, desligado %d quadros)", on_hud, off_hud);
                CHECK(alive_on >= 10 && on_body == alive_on, "ratinho deveria ficar avermelhado na fase ligada (%d de %d quadros)", on_body, alive_on);
                CHECK(off_body == 0, "ratinho nao pode ficar avermelhado na fase desligada (%d quadros)", off_body);
            }
        }
        if (f == 280) { g_mice[1].lives = 0; g_mice[1].out = 1; g_mice[1].state = S_OUT; }
        if (f == 300) { shot("lives_over"); CHECK(g_phase == PH_OVER, "modo vidas deveria terminar (fase %d)", g_phase); exit(0); }
    }
}

static void finish(void)
{
#ifndef NO_TV_ADJUST                                               /* ajuste de TV: 2560 VCK a partir de 636, igual em 240p, 640x240 e 480i */
    CHECK(softgs_display_w == 2560, "janela de video: %d VCK, esperado 2560", softgs_display_w);
    CHECK(softgs_start_x == 636, "inicio da janela de video: %d VCK, esperado 636 (492 + 160 de centragem - 2 pixels de jogo)", softgs_start_x);
#endif
    char wav[512];
    int pk = 0;
    snprintf(wav, sizeof wav, "%s/%d_audio.wav", outdir, scenario);
    softgs_audio_wav(wav, &pk);
    printf("audio enviado ao audsrv: pico %d, quadros sem dados (underrun) %d\n", pk, softgs_audio_underruns);
    CHECK(softgs_audio_underruns == 0, "o buffer de audio esvaziou %d vezes", softgs_audio_underruns);
    CHECK(pk > 500, "nenhum som chegou ao audsrv (pico %d)", pk);
    CHECK(pk < 30000, "som alto demais (pico %d)", pk);
    printf("VRAM de texturas: %d KB (sobram ~1700 KB depois dos 2 buffers de video)\n", softgs_vram_used / 1024);
    if (softgs_vram_used > 1700 * 1024) { printf("FALHOU: texturas demais para a VRAM\n"); fails++; }
    printf(fails ? "capturas: %d falha(s)\n" : "capturas: ok (cenario %d)\n", fails ? fails : scenario);
    fflush(stdout);
    if (fails) _exit(1);
}

int main(int argc, char **argv)
{
    if (argc > 1) outdir = argv[1];
    if (argc > 2) scenario = atoi(argv[2]);
    if (scenario == 2) softgs_tap[0] = 1;
    if (scenario == 3) softgs_tap[1] = 1;
    if (scenario == 4) { softgs_tap[0] = 1; softgs_mtap_loaded = 0; }
    softgs_pad = script;
    softgs_on_frame = on_frame;
    atexit(finish);
    return game_main();
}
