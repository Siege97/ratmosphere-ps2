/*
 * Ratmosphere - sintetizador de efeitos sonoros (sem dependências de PS2: compila em qualquer C99).
 * Reproduz os blips (osciladores com rampa exponencial de frequência e de volume), o ruído e as 4 amostras do jogo web.
 * main.c só empurra as amostras geradas por audio_mix() para o audsrv.
 */
#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>

#define AUDIO_RATE 48000          /* Hz, mono (o main.c duplica para estéreo) */
#define AUDIO_VOICES 24
#define AUDIO_MASTER 1.5f         /* ganho global sobre o nível do jogo web (+50%); a soma é limitada em 16 bits */

void audio_init(void);                          /* silencia tudo */
void audio_play(int sfx, int arg);              /* dispara um efeito (Sfx de game.h; arg: ver game.h) */
void audio_mix(int16_t *out, int n);            /* gera n amostras mono de 16 bits */
int audio_voices_active(void);                  /* vozes ainda tocando (para testes) */

#endif
