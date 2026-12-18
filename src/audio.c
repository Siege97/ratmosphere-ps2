/* Ratmosphere - sintetizador de efeitos sonoros. Veja audio.h. Fórmulas do jogo web (blip, noise, playPop/Chain/Slap/Alarm). */
#include <math.h>
#include <string.h>
#include "audio.h"
#include "audio_data.h"
#include "game.h"

enum { V_OFF, V_OSC, V_NOISE, V_SAMPLE };
enum { W_SQUARE, W_TRIANGLE, W_SINE };

typedef struct {
    int kind, wave;
    int delay;                    /* amostras até começar */
    int len, pos;                 /* duração e posição (osciladores e ruído) */
    float vol, f, fmul, g, gmul;  /* volume, frequência atual e fator por amostra, ganho atual e fator por amostra */
    float phase;
    uint32_t seed;
    const unsigned char *data;    /* amostras: valores 0..31 */
    int dlen;
    uint64_t sp, sstep;           /* posição na amostra e passo por amostra de saída, em ponto fixo 32.32 (sem deriva) */
    int muffle;                   /* passa-baixas de 600 Hz (impacto abafado) */
    float b0, b1, b2, a1, a2, z1, z2;
} Voice;

static Voice voices[AUDIO_VOICES];
static uint32_t noise_seed = 0x1234567u;

void audio_init(void) { memset(voices, 0, sizeof voices); }

int audio_voices_active(void)
{
    int n = 0;
    for (int i = 0; i < AUDIO_VOICES; i++) if (voices[i].kind != V_OFF) n++;
    return n;
}

static Voice *alloc_voice(void)
{
    Voice *best = &voices[0];
    for (int i = 0; i < AUDIO_VOICES; i++) {
        if (voices[i].kind == V_OFF) return &voices[i];
        const int rem = voices[i].delay + (voices[i].len - voices[i].pos);
        const int brem = best->delay + (best->len - best->pos);
        if (rem < brem) best = &voices[i];
    }
    return best;                                                 /* cheio: rouba a que está para acabar */
}

static int ms(float t) { return (int)(t * AUDIO_RATE / 1000.0f + 0.5f); }

/* blip(f0, f1, d, type, vol): rampa exponencial de frequência f0->f1 e de ganho vol->0.001 em d segundos */
static void blip(int delay_ms, float f0, float f1, float d, int wave, float vol)
{
    Voice *v = alloc_voice();
    memset(v, 0, sizeof *v);
    v->kind = V_OSC; v->wave = wave; v->delay = ms((float)delay_ms);
    v->len = (int)(d * AUDIO_RATE + 0.5f);
    if (v->len < 1) v->len = 1;
    v->vol = vol; v->f = f0; v->fmul = powf(f1 / f0, 1.0f / v->len);
    v->g = vol; v->gmul = powf(0.001f / vol, 1.0f / v->len);
}

/* noise(d, vol): ruído branco com decaimento linear */
static void noise(int delay_ms, float d, float vol)
{
    Voice *v = alloc_voice();
    memset(v, 0, sizeof *v);
    v->kind = V_NOISE; v->delay = ms((float)delay_ms);
    v->len = (int)(d * AUDIO_RATE + 0.5f);
    if (v->len < 1) v->len = 1;
    v->vol = vol;
    v->seed = (noise_seed = noise_seed * 1664525u + 1013904223u) | 1u;
}

static void sample(int delay_ms, const unsigned char *data, int dlen, int rate, float vol, int muffle)
{
    Voice *v = alloc_voice();
    memset(v, 0, sizeof *v);
    v->kind = V_SAMPLE; v->delay = ms((float)delay_ms);
    v->data = data; v->dlen = dlen; v->sstep = ((uint64_t)rate << 32) / AUDIO_RATE; v->vol = vol; v->muffle = muffle;
    v->len = (int)((float)dlen * AUDIO_RATE / rate) + 1;
    if (muffle) {                                               /* biquad passa-baixas (RBJ), 600 Hz, Q = 1, como o BiquadFilter padrão */
        const float w0 = 2 * 3.14159265f * 600.0f / AUDIO_RATE, al = sinf(w0) / (2 * 1.0f), cw = cosf(w0);
        const float a0 = 1 + al;
        v->b0 = (1 - cw) / 2 / a0; v->b1 = (1 - cw) / a0; v->b2 = v->b0;
        v->a1 = -2 * cw / a0; v->a2 = (1 - al) / a0;
    }
}

void audio_play(int id, int arg)
{
    switch (id) {
    case SFX_FLAP:  blip(0, 260, 430, 0.07f, W_SQUARE, 0.04f); break;
    case SFX_LAND:  blip(0, 120, 70, 0.06f, W_SQUARE, 0.04f); break;
    case SFX_BONK:  blip(0, 190, 120, 0.05f, W_SQUARE, 0.04f); break;
    case SFX_POP:                                               /* amostra do estouro + som original, juntos */
        sample(0, SMP_POP, SMP_POP_LEN, SMP_POP_RATE, 0.45f, 0);
        noise(0, 0.12f, 0.1f); blip(0, 520, 140, 0.09f, W_SQUARE, 0.05f);
        break;
    case SFX_DASH:  noise(0, 0.06f, 0.05f); blip(0, 330, 620, 0.06f, W_SQUARE, 0.04f); break;
    case SFX_CHAIN:                                             /* corrente: 3 repetições da amostra, cada vez mais baixas, + clank */
        sample(0, SMP_CHAIN, SMP_CHAIN_LEN, SMP_CHAIN_RATE, 0.1275f, 0);
        sample(90, SMP_CHAIN, SMP_CHAIN_LEN, SMP_CHAIN_RATE, 0.1275f * 0.4f, 0);
        sample(180, SMP_CHAIN, SMP_CHAIN_LEN, SMP_CHAIN_RATE, 0.1275f * 0.16f, 0);
        noise(0, 0.07f, 0.025f); blip(0, 900, 300, 0.05f, W_SQUARE, 0.014f);
        break;
    case SFX_POINT: blip(0, 660, 990, 0.09f, W_SQUARE, 0.05f); break;
    case SFX_BOING: blip(0, 180, 560, 0.15f, W_TRIANGLE, 0.09f); break;
    case SFX_SLAP:                                              /* impacto no chão: tapa + baque grave */
        sample(0, SMP_SLAP, SMP_SLAP_LEN, SMP_SLAP_RATE, 0.525f, 0);
        blip(0, 100, 38, 0.22f, W_TRIANGLE, 0.105f); noise(0, 0.1f, 0.075f);
        break;
    case SFX_SLAP_SOFT:                                         /* em plataforma de borracha: abafado e mais baixo */
        sample(0, SMP_SLAP, SMP_SLAP_LEN, SMP_SLAP_RATE, 0.45f, 1);
        blip(0, 90, 36, 0.2f, W_TRIANGLE, 0.075f);
        break;
    case SFX_PLOP:                                              /* "glub": bolhas graves que sobem de tom */
        blip(0, 130, 400, 0.08f, W_SINE, 0.7f);
        blip(85, 95, 300, 0.1f, W_SINE, 0.6f);
        blip(190, 160, 520, 0.05f, W_SINE, 0.32f);
        break;
    case SFX_PLUNGE_FALL: blip(0, 420, 70, 0.8f, W_TRIANGLE, 0.07f); break;
    case SFX_TICK:  blip(0, arg ? 900.0f : 1300.0f, arg ? 850.0f : 1200.0f, 0.025f, W_SQUARE, 0.05f); break;
    case SFX_ALARM: sample(0, SMP_ALARM, SMP_ALARM_LEN, SMP_ALARM_RATE, 0.3f, 0); break;
    case SFX_WIN: {
        static const float F[4] = { 523, 659, 784, 1047 };
        for (int i = 0; i < 4; i++) blip(i * 110, F[i], F[i], i == 3 ? 0.3f : 0.1f, W_SQUARE, 0.05f);
        break; }
    case SFX_LOSE: {
        static const float F[3] = { 392, 330, 262 };
        for (int i = 0; i < 3; i++) blip(i * 170, F[i], F[i] * 0.97f, i == 2 ? 0.35f : 0.14f, W_TRIANGLE, 0.08f);
        break; }
    case SFX_RECHARGE: blip(0, 700, 900, 0.05f, W_SQUARE, 0.03f); break;
    case SFX_MENU_MOVE: blip(0, 380, 380, 0.03f, W_SQUARE, 0.03f); break;
    case SFX_MENU_PLAYERS: blip(0, 440.0f + arg * 80, 440.0f + arg * 80, 0.05f, W_SQUARE, 0.04f); break;
    case SFX_MENU_MODE: blip(0, 620, 620, 0.05f, W_SQUARE, 0.04f); break;
    case SFX_MENU_VALUE: blip(0, 500.0f + arg * 90, 500.0f + arg * 90, 0.05f, W_SQUARE, 0.04f); break;
    case SFX_JOIN: blip(0, 500, 900, 0.08f, W_SQUARE, 0.05f); break;
    case SFX_LEAVE: blip(0, 500, 250, 0.08f, W_SQUARE, 0.04f); break;
    case SFX_PAUSE: blip(0, 300, 200, 0.08f, W_SQUARE, 0.04f); break;
    case SFX_RESUME: blip(0, 300, 450, 0.08f, W_SQUARE, 0.04f); break;
    default: break;
    }
}

static float wave_at(int wave, float ph)                         /* ph em [0,1) */
{
    if (wave == W_SQUARE) return ph < 0.5f ? 1.0f : -1.0f;
    if (wave == W_TRIANGLE) return ph < 0.5f ? 4 * ph - 1 : 3 - 4 * ph;
    float x = ph < 0.5f ? ph : ph - 1;                           /* seno por aproximação parabólica (erro < 0,1%) */
    float y = 8 * x * (1 - 2 * fabsf(x));
    return 0.225f * (y * fabsf(y) - y) + y;
}

void audio_mix(int16_t *out, int n)
{
    for (int i = 0; i < n; i++) {
        float acc = 0;
        for (int k = 0; k < AUDIO_VOICES; k++) {
            Voice *v = &voices[k];
            if (v->kind == V_OFF) continue;
            if (v->delay > 0) { v->delay--; continue; }
            float s = 0;
            if (v->kind == V_OSC) {
                s = wave_at(v->wave, v->phase) * v->g;
                v->phase += v->f / AUDIO_RATE; if (v->phase >= 1) v->phase -= 1;
                v->f *= v->fmul; v->g *= v->gmul;
                if (++v->pos >= v->len) v->kind = V_OFF;
            } else if (v->kind == V_NOISE) {
                v->seed = v->seed * 1664525u + 1013904223u;
                const float r = (float)(v->seed >> 8) / 8388608.0f - 1.0f;
                s = r * (1.0f - (float)v->pos / v->len) * v->vol;
                if (++v->pos >= v->len) v->kind = V_OFF;
            } else {
                const int i0 = (int)(v->sp >> 32);
                if (i0 >= v->dlen) { v->kind = V_OFF; continue; }
                const float fr = (float)(uint32_t)v->sp * (1.0f / 4294967296.0f);
                const float a = ((float)v->data[i0] / 31.0f - 0.5f) * 2;
                const float b = i0 + 1 < v->dlen ? ((float)v->data[i0 + 1] / 31.0f - 0.5f) * 2 : a;
                s = (a + (b - a) * fr) * v->vol;
                v->sp += v->sstep;
                if (v->muffle) {                                 /* biquad, forma direta transposta II */
                    const float y = v->b0 * s + v->z1;
                    v->z1 = v->b1 * s - v->a1 * y + v->z2;
                    v->z2 = v->b2 * s - v->a2 * y;
                    s = y;
                }
            }
            acc += s;
        }
        int q = (int)(acc * AUDIO_MASTER * 32767.0f);
        out[i] = (int16_t)(q > 32767 ? 32767 : (q < -32768 ? -32768 : q));
    }
}
