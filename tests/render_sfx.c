/* Gera um WAV com todos os efeitos sonoros em sequência (para ouvir e comparar com o jogo web). Uso: render_sfx <arquivo.wav> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/audio.h"
#include "../src/game.h"

static const struct { int id, arg; const char *name; } LIST[] = {
    { SFX_FLAP, 0, "bater asas" }, { SFX_LAND, 0, "pouso" }, { SFX_BONK, 0, "batida no teto/balao" }, { SFX_POP, 0, "balao estoura" },
    { SFX_DASH, 0, "dash" }, { SFX_CHAIN, 0, "corrente" }, { SFX_POINT, 0, "ponto" }, { SFX_BOING, 0, "boing da gosma" },
    { SFX_SLAP, 0, "tapa no chao" }, { SFX_SLAP_SOFT, 0, "tapa abafado (gosma)" }, { SFX_PLOP, 0, "plop na lava" },
    { SFX_PLUNGE_FALL, 0, "queda na lava" }, { SFX_TICK, 1, "tique agudo" }, { SFX_TICK, 0, "tique grave" }, { SFX_ALARM, 0, "alarme (fim do tempo)" },
    { SFX_WIN, 0, "vitoria" }, { SFX_LOSE, 0, "derrota" }, { SFX_RECHARGE, 0, "dash recarregado" },
    { SFX_MENU_MOVE, 0, "menu: mover" }, { SFX_MENU_PLAYERS, 3, "menu: jogadores" }, { SFX_MENU_MODE, 0, "menu: modo" },
    { SFX_MENU_VALUE, 2, "menu: valor" }, { SFX_JOIN, 0, "entrar" }, { SFX_LEAVE, 0, "sair" }, { SFX_PAUSE, 0, "pausar" }, { SFX_RESUME, 0, "continuar" },
};

static void wr32(FILE *f, unsigned v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); fputc((v >> 16) & 255, f); fputc(v >> 24, f); }

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "sfx_preview.wav";
    const int n = (int)(sizeof LIST / sizeof LIST[0]);
    const int slot = AUDIO_RATE * 2;                      /* 2 s por efeito (o alarme dura 1,8 s) */
    int16_t *pcm = calloc((size_t)n * slot, sizeof(int16_t));
    for (int i = 0; i < n; i++) {
        audio_init();
        audio_play(LIST[i].id, LIST[i].arg);
        audio_mix(pcm + (size_t)i * slot, slot);
        printf("%5.1f s  %s\n", i * 2.0, LIST[i].name);
    }
    FILE *f = fopen(path, "wb");
    if (!f) return 1;
    const unsigned bytes = (unsigned)n * slot * 2;
    fwrite("RIFF", 1, 4, f); wr32(f, 36 + bytes); fwrite("WAVEfmt ", 1, 8, f);
    wr32(f, 16); fputc(1, f); fputc(0, f); fputc(1, f); fputc(0, f); wr32(f, AUDIO_RATE); wr32(f, AUDIO_RATE * 2); fputc(2, f); fputc(0, f); fputc(16, f); fputc(0, f);
    fwrite("data", 1, 4, f); wr32(f, bytes);
    fwrite(pcm, 2, (size_t)n * slot, f);
    fclose(f);
    return 0;
}
