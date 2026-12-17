/*
 * Roda o main.c de verdade (renomeado para game_main) sobre o GS por software e salva capturas de tela em PNG:
 * menu, partida, pausa, contagem final e fim de partida, nos dois modos. Uso: render_screens <pasta de saída>
 * Também confere o uso de VRAM das texturas e que os desenhos realmente aparecem (pixels diferentes do fundo).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "softgs/softgs.h"
#include "../src/game.h"

extern int game_main(void);
static const char *outdir = ".";
static int scenario = 0;          /* 0 = modo tempo (pad 0 e 1), 1 = modo vidas */
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FALHOU: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static void shot(const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%d_%s.png", outdir, scenario, name);
    softgs_dump_png(path);
}

/* roteiro dos controles: cada botão é pressionado por 1 quadro (como um toque) */
static u16 script(int f, int port)
{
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
    if (scenario == 0) {
        if (f == 20) shot("title");
        if (f == 70) { shot("title_joined"); CHECK(g_mice[0].ctl == 0 && g_mice[1].ctl == 1, "pads deveriam controlar as vagas 0 e 1"); }
        if (f == 85) CHECK(g_phase == PH_PLAY, "Start deveria iniciar a partida (fase %d)", g_phase);
        if (f == 200) shot("play");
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
        if (f == 220) { g_mice[1].lives = 0; g_mice[1].out = 1; g_mice[1].state = S_OUT; }
        if (f == 300) { shot("lives_over"); CHECK(g_phase == PH_OVER, "modo vidas deveria terminar (fase %d)", g_phase); exit(0); }
    }
}

static void finish(void)
{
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
    softgs_pad = script;
    softgs_on_frame = on_frame;
    atexit(finish);
    return game_main();
}
