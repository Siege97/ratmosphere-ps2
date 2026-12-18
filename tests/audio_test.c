/* Testes do sintetizador (audio.c): amplitude, duração, frequência, atrasos, amostras e limite de vozes. Rode com tests/run.sh */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "../src/audio.h"
#include "../src/audio_data.h"
#include "../src/game.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FALHOU: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
#define SEC(n) ((int)((n) * AUDIO_RATE))

static int16_t buf[AUDIO_RATE * 4];
static void render(int sfx, int arg, float secs)
{
    memset(buf, 0, sizeof buf);
    audio_init();
    audio_play(sfx, arg);
    audio_mix(buf, SEC(secs));
}
static int peak(int a, int b) { int p = 0; for (int i = a; i < b; i++) { int v = abs(buf[i]); if (v > p) p = v; } return p; }
static int crossings(int a, int b) { int c = 0; for (int i = a + 1; i < b; i++) if ((buf[i - 1] < 0) != (buf[i] < 0)) c++; return c; }
static int last_sound(void) { int l = -1; for (int i = 0; i < SEC(4); i++) if (abs(buf[i]) > 8) l = i; return l; }

static void test_blip_shape(void)
{
    render(SFX_FLAP, 0, 0.2f);                                        /* blip(260,430,0.07,'square',0.04) */
    const int p = peak(0, SEC(0.01f));
    CHECK(p > 1250 * AUDIO_MASTER && p < 1330 * AUDIO_MASTER, "flap: pico %d (esperado ~%d = 0.04 de fundo de escala x ganho global)", p, (int)(1311 * AUDIO_MASTER));
    const int c = crossings(0, SEC(0.02f));
    CHECK(c >= 8 && c <= 14, "flap: %d cruzamentos em 20 ms (esperado ~11, 260 a 290 Hz)", c);
    CHECK(peak(SEC(0.075f), SEC(0.2f)) == 0, "flap: deveria calar depois de 70 ms");
    const int p2 = peak(SEC(0.06f), SEC(0.07f));
    CHECK(p2 < p / 3, "flap: o volume deveria cair em rampa (início %d, fim %d)", p, p2);
}

static void test_envelopes_exponential(void)
{
    render(SFX_FLAP, 0, 0.2f);
    /* ganho exponencial: vol * (0.001/vol)^(t/d); em t = d/2 vale vol * sqrt(0.001/0.04) = 0.158 * vol */
    const int mid = peak(SEC(0.033f), SEC(0.037f));
    CHECK(mid > 1311 * AUDIO_MASTER * 0.13f && mid < 1311 * AUDIO_MASTER * 0.2f, "flap: meio da rampa %d (esperado ~%d)", mid, (int)(207 * AUDIO_MASTER));
}

static void test_sequence_and_delays(void)
{
    render(SFX_WIN, 0, 1.0f);                                         /* 523, 659, 784, 1047 Hz a cada 110 ms */
    const int c2 = crossings(SEC(0.115f), SEC(0.205f));               /* 659 Hz em 90 ms: ~119 cruzamentos */
    CHECK(c2 >= 108 && c2 <= 128, "win: 2º tom com %d cruzamentos (esperado ~119)", c2);
    const int c4 = crossings(SEC(0.335f), SEC(0.425f));               /* 1047 Hz em 90 ms: ~188 */
    CHECK(c4 >= 175 && c4 <= 200, "win: 4º tom com %d cruzamentos (esperado ~188)", c4);
    const int end = last_sound();
    CHECK(end > SEC(0.60f) && end < SEC(0.66f), "win: termina em %.3f s (esperado ~0.63)", (float)end / AUDIO_RATE);

    render(SFX_PLOP, 0, 0.5f);                                        /* 3 bolhas: 0, 85 e 190 ms */
    CHECK(peak(SEC(0.0f), SEC(0.01f)) > 10000, "plop: 1ª bolha forte (%d)", peak(0, SEC(0.01f)));
    CHECK(peak(SEC(0.085f), SEC(0.095f)) > 8000, "plop: 2ª bolha começa em 85 ms");
    CHECK(peak(SEC(0.19f), SEC(0.2f)) > 4000, "plop: 3ª bolha começa em 190 ms");
    CHECK(peak(SEC(0.25f), SEC(0.5f)) < 40, "plop: acaba em ~240 ms");
}

static float samp(const unsigned char *d, double pos, int len)
{
    const int i0 = (int)pos;
    const float fr = (float)(pos - i0), a = ((float)d[i0] / 31 - 0.5f) * 2, b = i0 + 1 < len ? ((float)d[i0 + 1] / 31 - 0.5f) * 2 : a;
    return a + (b - a) * fr;
}

static void test_samples(void)
{
    render(SFX_ALARM, 0, 2.2f);                                       /* playAlarm(0.3): amostra de 1,8 s a 22 kHz */
    int worst = 0;
    for (int i = 0; i < SEC(1.7f); i += 7) {
        const float ref = samp(SMP_ALARM, (double)i * SMP_ALARM_RATE / AUDIO_RATE, SMP_ALARM_LEN) * 0.3f * AUDIO_MASTER * 32767.0f;
        const int d = abs((int)(ref - buf[i]));
        if (d > worst) worst = d;
    }
    CHECK(worst <= 2, "alarme: diferença máxima %d (esperado <= 2) entre a amostra reamostrada e a referência", worst);
    const int end = last_sound();
    CHECK(end > SEC(1.78f) && end <= SEC(1.82f), "alarme: dura %.3f s (esperado 1.8)", (float)end / AUDIO_RATE);

    render(SFX_POP, 0, 0.3f);                                         /* amostra a 11 kHz + ruído + blip */
    CHECK(peak(0, SEC(0.02f)) > 1000, "pop: som presente");
    CHECK(peak(SEC(0.16f), SEC(0.3f)) == 0, "pop: termina em ~0.14 s (amostra) / 0.12 s (ruído)");

    render(SFX_CHAIN, 0, 1.0f);                                       /* 3 repetições: 0, 90, 180 ms, cada vez mais baixas */
    const int a = peak(SEC(0.0f), SEC(0.02f)), b = peak(SEC(0.30f), SEC(0.40f));
    CHECK(a > 0 && b > 0, "corrente: som nas repetições (%d, %d)", a, b);
    CHECK(last_sound() > SEC(0.55f) && last_sound() < SEC(0.60f), "corrente: termina em %.3f s (esperado ~0.56 = 0.18 + 0.38)", (float)last_sound() / AUDIO_RATE);
}

static void test_muffled_slap(void)
{
    render(SFX_SLAP, 0, 0.5f);
    const int hard = crossings(0, SEC(0.04f));
    render(SFX_SLAP_SOFT, 0, 0.5f);
    const int soft = crossings(0, SEC(0.04f));
    for (int i = 0; i < SEC(0.5f); i++) if (abs(buf[i]) > 20000) { CHECK(0, "slap abafado estourou (%d)", buf[i]); break; }
    CHECK(soft < hard, "o tapa abafado deveria ter menos agudos (cruzamentos %d vs %d)", soft, hard);
}

static void test_all_sounds_sane(void)
{
    for (int id = 1; id < SFX_COUNT; id++) {
        render(id, 2, 3.0f);
        int p = peak(0, SEC(3.0f));
        CHECK(p > 100, "efeito %d sem som (pico %d)", id, p);
        CHECK(p < 30000, "efeito %d alto demais (pico %d)", id, p);
        CHECK(last_sound() < SEC(2.0f), "efeito %d dura demais (%.2f s)", id, (float)last_sound() / AUDIO_RATE);
        CHECK(audio_voices_active() == 0, "efeito %d deixou vozes ligadas", id);
    }
}

static void test_voice_limit(void)
{
    audio_init();
    for (int i = 0; i < 200; i++) audio_play(SFX_CHAIN + (i % 6), i);
    CHECK(audio_voices_active() <= AUDIO_VOICES, "vozes acima do limite: %d", audio_voices_active());
    audio_mix(buf, SEC(3.0f));
    int p = peak(0, SEC(3.0f));
    CHECK(p > 0, "som com muitas vozes");
    audio_mix(buf, SEC(3.0f));
    CHECK(audio_voices_active() == 0, "vozes deveriam acabar (%d ativas)", audio_voices_active());
    for (int i = 0; i < SEC(3.0f); i++) if (buf[i] != 0) { CHECK(0, "silêncio esperado depois que tudo acabou"); break; }
}

static void test_cpu_cost(void)
{
    audio_init();
    const clock_t t0 = clock();
    for (int r = 0; r < 10; r++) {                                    /* 10 s de áudio com ~12 vozes tocando o tempo todo */
        for (int k = 0; k < 6; k++) { audio_play(SFX_CHAIN, 0); audio_play(SFX_SLAP, 0); }
        for (int c = 0; c < AUDIO_RATE / 800; c++) audio_mix(buf, 800);
    }
    const double s = (double)(clock() - t0) / CLOCKS_PER_SEC;
    printf("audio: 10 s mixados em %.3f s no PC (cerca de %.2f%% de um núcleo)\n", s, s * 10);
    CHECK(s < 1.0, "mixagem lenta demais no PC: %.2f s", s);
}

int main(void)
{
    test_blip_shape();
    test_envelopes_exponential();
    test_sequence_and_delays();
    test_samples();
    test_muffled_slap();
    test_all_sounds_sane();
    test_voice_limit();
    test_cpu_cost();
    printf(fails ? "%d teste(s) de áudio falharam\n" : "audio: todos os testes passaram\n", fails);
    return fails ? 1 : 0;
}
