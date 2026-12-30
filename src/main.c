/*
 * Ratmosphere PS2 - vídeo (gsKit) e controles (libpad).
 * Toda a lógica vive em game.c (física, bots, combate, pontuação, modos, menu) e os sprites, o cenário, os efeitos
 * e a fonte são gerados em código (sprites.c, scenery.c, effects.c, font*.c); tudo isso é testado no PC contra o
 * jogo web. Aqui só há desenho e leitura de controle. Cena em escala 2x.
 *
 * Som: audio.c sintetiza os efeitos (blips, ruído e as 4 amostras do jogo web) e o audsrv toca. Se o áudio não
 * iniciar, o jogo segue em silêncio.
 *
 * Controles: até 4 jogadores. Controles nas portas 1 e 2 e, com multitap, nos slots dele (veja scan_pads):
 *   D-pad = mover / direção do dash     X ou O = bater asas     Quadrado ou Triângulo = dash (com ↑ ou ↓ = dash vertical)
 *   Start = iniciar / pausar / continuar / reiniciar
 *   Select = (tela inicial) entrar ou sair do jogo; (pausa e fim de partida) voltar ao menu; (jogando) mostrar hitboxes
 *   Tela inicial: ↑ ↓ escolhem a linha, ← → mudam o valor
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <libpad.h>
#ifndef NO_MTAP
#include <libmtap.h>
#endif
#include <audsrv.h>
#include <sbv_patches.h>
#include <math.h>
#include "game.h"
#include "sprites.h"
#include "scenery.h"
#include "effects.h"
#include "font.h"
#include "audio.h"
#include "hudfont.h"

/* Modo de vídeo (variante de build):
 *   padrão          : 320x240 progressivo (240p), escala 1x1
 *   VIDEO_640X240   : 640x240 progressivo, escala 2x1 (pixels quadrados em 4:3); alternativa se o 320 não for aceito pela TV
 *   VIDEO_480I      : 640x448 entrelaçado, escala 2x2
 *   Em todos os modos vale o AJUSTE DE TV (ver README, "Ajuste de vídeo para TV de tubo"): janela de vídeo de 2560 VCK
 *   (4:3 quadrado) deslocada TV_SHIFT pixels de jogo para a esquerda. Desligar: make NO_TV_ADJUST=1.
 * Overscan: a área que TV e emulador realmente mostram em NTSC é ~224 linhas (o PCSX2 recorta ~8 linhas em cima e em
 * baixo de um quadro de 240). Por isso o campo de 224 linhas é centrado e ocupa exatamente essa janela, e o HUD NÃO tem
 * faixa própria: fica sobre a faixa do teto, entre a corrente e os espinhos. */
#if defined(VIDEO_480I)
#define SX 2
#define SY 2
#elif defined(VIDEO_640X240)
#define SX 2
#define SY 1
#else
#define SX 1
#define SY 1
#endif
#define HUD_STRIP 0                           /* >0 reservaria linhas acima do campo (não cabem na janela visível de 224 linhas) */
#define NPADS GAME_MAX_PADS                   /* controles lógicos (jogadores): 4 */
#define SAFE_X 16                             /* margem de overscan (~5% de 640x448 em pixels de jogo): textos e HUD ficam dentro dela */
#define SAFE_Y 11
#if HUD_STRIP
#define HUD_DY (-HUD_STRIP)                   /* faixa própria acima do campo, como no jogo web */
#else
#define HUD_DY 12                             /* sem espaço para a faixa: o HUD fica sobre o teto, dentro da margem segura */
#endif

static char padBuf[2][4][256] __attribute__((aligned(64)));   /* [porta][slot do multitap] */

/* ---------- som (audsrv; os módulos IOP vão embutidos no ELF) ---------- */
extern unsigned char audsrv_irx[];
extern unsigned int size_audsrv_irx;
extern unsigned char freesd_irx[];
extern unsigned int size_freesd_irx;
#ifndef MAX_VOLUME
#define MAX_VOLUME 0x3fff
#endif
#define AUDIO_FRAME_BYTES 1600                /* margem de ~2 quadros de áudio (estéreo de 16 bits) */
static int audio_ok;                           /* liga quando todos os passos do som terminarem */
static int audio_step;                /* passo atual da inicialização do som (AS_*); falha = valor negativo, o jogo segue sem som */
static int audio_cap;                          /* bytes do buffer do audsrv */

enum { AS_WAIT, AS_PATCH, AS_FREESD, AS_AUDSRV, AS_INIT, AS_FORMAT, AS_OK, AS_OFF,
       AS_ERR_FREESD = -1, AS_ERR_AUDSRV = -2, AS_ERR_INIT = -3, AS_ERR_FORMAT = -4, AS_ERR_BUFFER = -5 };

/* O som sobe uma etapa por quadro, no laço principal, depois do primeiro quadro na tela: assim, se uma chamada travar
   (carregar módulo de buffer em BIOS antiga, ou a audsrv_init() da biblioteca, que gira para sempre quando o módulo não
   está no IOP), o jogo já abriu. Qualquer falha deixa o jogo sem som, sem aviso na tela. */
static void audio_advance(void)
{
#ifdef NO_AUDIO
    audio_step = AS_OFF;
    return;
#else
    static int frames;
    if (audio_step == AS_WAIT) { if (++frames >= 3) audio_step = AS_PATCH; return; }       /* deixa o menu aparecer primeiro */
    int ret = 0, id;
    switch (audio_step) {
    case AS_PATCH:
        sbv_patch_enable_lmb();                                                 /* libera SifExecModuleBuffer em BIOS antiga */
        audio_step = AS_FREESD;
        break;
    case AS_FREESD:
        id = SifExecModuleBuffer(freesd_irx, size_freesd_irx, 0, NULL, &ret);   /* libsd livre: nao depende da BIOS */
        audio_step = (id < 0 || ret != 0) ? AS_ERR_FREESD : AS_AUDSRV;
        break;
    case AS_AUDSRV:
        id = SifExecModuleBuffer(audsrv_irx, size_audsrv_irx, 0, NULL, &ret);
        audio_step = (id < 0 || ret != 0) ? AS_ERR_AUDSRV : AS_INIT;
        break;
    case AS_INIT:
        audio_step = audsrv_init() != 0 ? AS_ERR_INIT : AS_FORMAT;
        break;
    case AS_FORMAT: {
        audsrv_fmt_t fmt;
        fmt.freq = AUDIO_RATE; fmt.bits = 16; fmt.channels = 2;
        if (audsrv_set_format(&fmt) != AUDSRV_ERR_NOERROR) { audio_step = AS_ERR_FORMAT; break; }
        audsrv_set_volume(MAX_VOLUME);
        audio_cap = audsrv_available();
        if (audio_cap < 4096) { audio_step = AS_ERR_BUFFER; break; }
        audio_init();
        audio_ok = 1;
        audio_step = AS_OK;
        break; }
    default: break;
    }
#endif
}

static void init_audio(void) { audio_step = AS_WAIT; }

/* leva os eventos de som da lógica ao sintetizador e mantém o buffer do audsrv cheio (~3 quadros de folga) */
static void pump_audio(void)
{
    for (int i = 0; i < g_nsfx; i++) audio_play(g_sfx[i].id, g_sfx[i].arg);
    g_nsfx = 0;
    if (!audio_ok) return;
    static int16_t mono[2400], st[4800];
    int target = 3 * AUDIO_FRAME_BYTES * 2;        /* 9600 bytes = 2400 amostras estéreo */
    if (target > audio_cap / 2) target = audio_cap / 2;
    const int avail = audsrv_available();
    int want = target - (audio_cap - avail);       /* bytes que faltam para chegar ao nível alvo */
    if (want > avail) want = avail;
    int n = want / 4;                              /* amostras estéreo */
    if (n > 2400) n = 2400;
    if (n < 64) return;
    audio_mix(mono, n);
    for (int i = 0; i < n; i++) st[2 * i] = st[2 * i + 1] = mono[i];
    audsrv_play_audio((const char *)st, n * 4);
}

/* ---------- controles ----------
 * Fisicamente: 2 portas, e cada uma pode ter um multitap com 4 slots. Logicamente: 4 jogadores (0..3).
 * Cada controle físico que aparece (estado estável) ganha o menor jogador livre, na ordem de prioridade abaixo, e o
 * vínculo é fixo dali em diante: se um controle desconectar, os outros NÃO trocam de jogador no meio da partida.
 * Sem multitap isso dá exatamente o comportamento anterior (porta 1 = jogador 1, porta 2 = jogador 2). */
static int mtap_ok;                           /* MTAPMAN carregou e mtapInit() deu certo */
static int tap_on[2];                         /* multitap conectado em cada porta */
static int slots_open[2];                     /* quantos slots da porta estão abertos (1 sem multitap, 4 com) */
static int lp_port[NPADS], lp_slot[NPADS];    /* jogador -> controle físico (-1 = livre) */
static int phys_owner[2][4];                  /* controle físico -> jogador (-1 = ninguém) */
static const int PRIO[8][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 0, 2 }, { 0, 3 }, { 1, 1 }, { 1, 2 }, { 1, 3 } };   /* { porta, slot } */

static void init_pad(void)
{
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
#ifndef NO_MTAP
    const int mt = SifLoadModule("rom0:MTAPMAN", 0, NULL);        /* falhar aqui só desliga o multitap */
#else
    const int mt = -1;
#endif
    SifLoadModule("rom0:PADMAN", 0, NULL);
    padInit(0);
#ifndef NO_MTAP
    if (mt >= 0 && mtapInit() == 1) { mtap_ok = 1; mtapPortOpen(0); mtapPortOpen(1); }
#else
    (void)mt;
#endif
    for (int p = 0; p < 2; p++) { padPortOpen(p, 0, padBuf[p][0]); slots_open[p] = 1; }
    memset(phys_owner, -1, sizeof phys_owner);
    memset(lp_port, -1, sizeof lp_port);
    memset(lp_slot, -1, sizeof lp_slot);
}

/* chamada a cada quadro: detecta multitaps e vincula controles novos a jogadores */
static void scan_pads(void)
{
#ifndef NO_MTAP
    if (mtap_ok)
        for (int p = 0; p < 2; p++) {
            const int on = mtapGetConnection(p) == 1;
            if (on && !tap_on[p] && g_phase == PH_TITLE) {          /* multitap apareceu: reabre a porta com os 4 slots */
                padPortClose(p, 0);
                for (int s = 0; s < 4; s++) padPortOpen(p, s, padBuf[p][s]);
                slots_open[p] = 4; tap_on[p] = 1;
            }
        }
#endif
    for (int k = 0; k < 8; k++) {
        const int port = PRIO[k][0], slot = PRIO[k][1];
        if (slot >= slots_open[port] || phys_owner[port][slot] >= 0) continue;
        if (padGetState(port, slot) != PAD_STATE_STABLE) continue;
        int pl = -1;
        for (int i = 0; i < NPADS && pl < 0; i++) if (lp_port[i] < 0) pl = i;
        if (pl < 0 && g_phase == PH_TITLE)                          /* sem vaga: só na tela inicial toma a de um controle que sumiu */
            for (int i = 0; i < NPADS && pl < 0; i++)
                if (padGetState(lp_port[i], lp_slot[i]) != PAD_STATE_STABLE) { phys_owner[lp_port[i]][lp_slot[i]] = -1; pl = i; }
        if (pl < 0) continue;
        lp_port[pl] = port; lp_slot[pl] = slot; phys_owner[port][slot] = pl;
    }
}

typedef struct { GSGLOBAL *gs; int ox, oy; } View;
static float clip_top = 0;                    /* o desenho do campo é recortado em y >= 0; o HUD baixa isso para escrever na faixa */

static GSTEXTURE tex_mouse[NUM_LOOKS];
static GSTEXTURE tex_sil;                     /* silhueta branca: flash do ratinho na recarga do dash (tingida por cor de vértice) */
static GSTEXTURE tex_balloon;                 /* balões + tiles da corrente + detritos */
static GSTEXTURE tex_bg;                      /* tijolos, grama e espinhos */
static GSTEXTURE tex_font;                    /* glifos 8x8 brancos */
static uint32_t sil_white[ATLAS_W * ATLAS_H] __attribute__((aligned(128)));
static int cur_alpha = 0x80;                  /* 0x80 = opaco; 0x40 = 50% (piscada de proteção) */
static int cur_tint = -1;                     /* -1 = sem tintura; senão 0xRRGGBB (a textura precisa ser branca) */

static void upload_texture(GSGLOBAL *gs, GSTEXTURE *t, void *mem, int w, int h)
{
    memset(t, 0, sizeof *t);
    t->Width = w;
    t->Height = h;
    t->PSM = GS_PSM_CT32;
    t->Mem = mem;
    t->Filter = GS_FILTER_NEAREST;
    t->Vram = gsKit_vram_alloc(gs, gsKit_texture_size(w, h, GS_PSM_CT32), GSKIT_ALLOC_USERBUFFER);
    gsKit_texture_upload(gs, t);
}

static float jsr(float v) { return floorf(v + 0.5f); }     /* Math.round do JavaScript */

static void rect(const View *v, float x, float y, float w, float h, u32 rgb)
{
    float x0 = jsr(x), y0 = jsr(y), x1 = jsr(x + w), y1 = jsr(y + h);
    if (x1 <= x0 || y1 <= y0) return;
    gsKit_prim_sprite(v->gs,
        v->ox + x0 * SX, v->oy + y0 * SY,
        v->ox + x1 * SX, v->oy + y1 * SY,
        1, GS_SETREG_RGBAQ((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, cur_alpha, 0x00));
}

static void outline(const View *v, float x, float y, float w, float h, u32 rgb)
{
    rect(v, x, y, w, 1, rgb);
    rect(v, x, y + h - 1, w, 1, rgb);
    rect(v, x, y, 1, h, rgb);
    rect(v, x + w - 1, y, 1, h, rgb);
}

/* No PS2 real, um sprite texturizado com UV inteiro lê o texel errado (1 texel deslocado para cima e para a esquerda, medido no teste de UV);
   o PCSX2 não mostra isso. Somar meio pixel de tela em UV faz a leitura cair no centro do texel nos dois. 0 desliga (teste de UV). */
static float uv_bias = 0.5f;

/* sprite texturizado recortado à tela do jogo; (u0,v0)-(u1,v1) em texels, podem estar invertidos (espelho) */
static void tsprite(const View *v, const GSTEXTURE *t, float x, float y, float w, float h,
                    float u0, float v0, float u1, float v1)
{
    const float cx0 = fmaxf(x, 0), cx1 = fminf(x + w, SCR_W);
    const float cy0 = fmaxf(y, clip_top), cy1 = fminf(y + h, SCR_H);
    if (cx1 <= cx0 || cy1 <= cy0) return;
    const float a0 = (cx0 - x) / w, a1 = (cx1 - x) / w, b0 = (cy0 - y) / h, b1 = (cy1 - y) / h;
    int tr = 0x80, tg = 0x80, tb = 0x80;                     /* GS: cor = textura * vértice / 0x80, então 0x80 = sem alteração */
    if (cur_tint >= 0) { tr = ((cur_tint >> 16) & 0xFF) / 2; tg = ((cur_tint >> 8) & 0xFF) / 2; tb = (cur_tint & 0xFF) / 2; }
    const float hu = uv_bias * (u1 - u0) / (w * SX), hv = uv_bias * (v1 - v0) / (h * SY);   /* meio pixel de tela, em texels */
    gsKit_prim_sprite_texture(v->gs, (GSTEXTURE *)t,
        v->ox + cx0 * SX, v->oy + cy0 * SY, u0 + (u1 - u0) * a0 + hu, v0 + (v1 - v0) * b0 + hv,
        v->ox + cx1 * SX, v->oy + cy1 * SY, u0 + (u1 - u0) * a1 + hu, v0 + (v1 - v0) * b1 + hv,
        1, GS_SETREG_RGBAQ(tr, tg, tb, cur_alpha, 0x00));
}

/* ponte entre o cenário (scenery.c) e o GS: retângulo da paleta com opacidade 0..1 */
static void scenery_fill(void *ctx, int x, int y, int w, int h, int pal, double alpha)
{
    const int saved = cur_alpha;
    cur_alpha = (int)(alpha * 0x80 + 0.5);
    rect((const View *)ctx, (float)x, (float)y, (float)w, (float)h, sprites_pal_rgb(pal));
    cur_alpha = saved;
}

/* ---------- texto (fonte 8x8 do jogo web; px = 8 ou 16 = tamanho da letra) ---------- */
static void draw_text(const View *v, const char *s, float x, float y, int px, int pal)
{
    cur_tint = (int)sprites_pal_rgb(pal);
    const float x0 = jsr(x), y0 = jsr(y);
    for (int i = 0; s[i]; i++) {
        int u, w;
        if (font_cell(s[i], &u, &w))
            tsprite(v, &tex_font, x0 + i * (px + 1), y0, (float)px, (float)px, (float)u, (float)w, (float)(u + 8), (float)(w + 8));
    }
    cur_tint = -1;
}

static void draw_text_c(const View *v, const char *s, float y, int px, int pal)
{
    draw_text(v, s, jsr((SCR_W - font_text_w(s, px)) / 2.0f), y, px, pal);
}

/* ratinho miniatura (10x6, parte do corpo do quadro "meio") do HUD e do ranking */
static void mini_mouse(const View *v, int look, float x, float y)
{
    int cx, cy;
    sprites_frame_cell(WING_MID, 0, EYES_OPEN, 0, &cx, &cy);
    tsprite(v, &tex_mouse[look], x, y, 10, 6, (float)(cx + 8 + 2), (float)(cy + 6 + 1), (float)(cx + 8 + 12), (float)(cy + 6 + 7));
}

/* ---------- cena ---------- */
static void draw_background(const View *v)
{
    tsprite(v, &tex_bg, 0, 0, SCR_W, SCR_H, 0, 0, SCR_W, SCR_H);
}

static void draw_lava(const View *v) { scenery_draw_lava(scenery_fill, (void *)v, g_clock); }

static void draw_chains(const View *v)
{
    for (int i = 0; i < g_nsolids; i++) {
        const Solid *c = &g_solids[i];
        if (c->t != T_CHAIN) continue;
        const float cx = (float)scenery_chain_cell_x(c), cy = (float)scenery_chain_cell_y(c);
        tsprite(v, &tex_balloon, c->x + game_chain_dx(c), c->y + game_chain_dy(c), 8, 8, cx, cy, cx + 8, cy + 8);
    }
}

static void draw_slime(const View *v)
{
    for (int i = 0; i < g_nsolids; i++)
        if (g_solids[i].t == T_RUBBER) scenery_draw_slime(scenery_fill, (void *)v, &g_solids[i], g_clock);
}

/* linha de Bresenham, em pixels do jogo (a corda do balão) */
static void line_px(const View *v, int x0, int y0, int x1, int y1, u32 rgb)
{
    const int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        if (x0 >= 0 && x0 < SCR_W) rect(v, (float)x0, (float)y0, 1, 1, rgb);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* ratinho desenhado com o ponto de referência em x (permite repetir do outro lado da tela) */
/* "vida zero" (modo vidas, contador em 0): o ratinho segue no jogo e pisca devagar em vermelho; morrer agora elimina.
   zero_life: fase "ligada" da piscada (1,5 Hz, como no jogo web), usada também no número do HUD; zero_life_flash: só com o ratinho vivo. */
static int zero_life(const Mouse *m)
{
    return g_opts.mode == MODE_LIVES && m->lives == 0 && !m->out && ((int)floorf(g_clock * 1.5f)) % 2 == 0;
}

static int zero_life_flash(const Mouse *m)
{
    return zero_life(m) && m->state == S_ALIVE;
}

static void draw_mouse_at(const View *v, const Mouse *m, float x)
{
    if (m->state == S_GONE || m->state == S_OUT) return;
    const int look = m->look;
    const int hx = (int)jsr(x + 4), hy = (int)jsr(m->y + 1);       /* ANCH = 1 */

    if (m->state == S_ALIVE) {
        for (int i = 0; i < 2; i++) {
            if (!m->balloons[i]) continue;
            const int al = i ? m->ba_pl : m->ba_cl, ad = i ? m->ba_pd : m->ba_cd;
            const int bxl = hx - 4 + game_balx(m, i) + al;
            const int byy = hy - 2 + ad;                           /* hy - corda */
            line_px(v, bxl + 3, byy, hx + (int)jsr((i ? 1 : -1) * (1 - m->cen)), hy, 0xC2C3C7);
            const float cx = (float)sprites_balloon_cell_x(look);
            tsprite(v, &tex_balloon, (float)bxl, (float)(byy - 8), 7, 8, cx, 0, cx + 7, 8);
        }
    }

    const int isDown = m->state == S_DOWN;
    const int dead = isDown || m->state == S_FALLING || m->state == S_PLUNGE;
    const int eyes = dead ? EYES_DEAD : (game_idle_blink(m, look) ? EYES_BLINK : EYES_OPEN);
    int cx, cy;
    sprites_frame_cell(game_wing_frame(m), game_legs(m), eyes, isDown, &cx, &cy);

    const float ox = jsr(x + 4);
    const float left = m->facing > 0 ? ox - (SPR_BX + 4) : ox - (SPR_CW - (SPR_BX + 4));
    const float u0 = m->facing > 0 ? (float)cx : (float)(cx + SPR_CW);
    const float u1 = m->facing > 0 ? (float)(cx + SPR_CW) : (float)cx;
    if (isDown) {                                                  /* caído: de cabeça para baixo */
        const float top = jsr(m->y + 4) - SPR_BY;
        tsprite(v, &tex_mouse[look], left, top, SPR_CW, SPR_CH, u0, (float)(cy + SPR_CH), u1, (float)cy);
        for (int k = 0; k < 3; k++) {                              /* estrelinhas girando */
            const float a = g_clock * 5 + k * 2.1f;
            rect(v, jsr(hx + cosf(a) * 5), jsr(m->y - 1 + sinf(a) * 2), 1, 1, 0xFFEC27);
        }
    } else {
        const float top = jsr(m->y) - SPR_BY;
        if (game_ring_frame(m) == 2) {                             /* 3º quadro do anel: silhueta na cor do corpo */
            cur_tint = (int)sprites_pal_rgb(sprites_body_color(look));
            tsprite(v, &tex_sil, left, top, SPR_CW, SPR_CH, u0, (float)cy, u1, (float)(cy + SPR_CH));
            cur_tint = -1;
        } else {
            tsprite(v, &tex_mouse[look], left, top, SPR_CW, SPR_CH, u0, (float)cy, u1, (float)(cy + SPR_CH));
            if (zero_life_flash(m)) {
                const int al = cur_alpha; cur_alpha = al / 2; cur_tint = (int)sprites_pal_rgb(8);
                tsprite(v, &tex_sil, left, top, SPR_CW, SPR_CH, u0, (float)cy, u1, (float)(cy + SPR_CH));
                cur_tint = -1; cur_alpha = al;
            }
        }
    }
}

static void draw_mouse(const View *v, const Mouse *m, int show_hitbox)
{
    cur_alpha = (m->blink > 0 && ((int)floorf(m->blink * 16)) % 2 == 0) ? 0x40 : 0x80;   /* piscada: 50% */
    draw_mouse_at(v, m, m->x);
    if (m->x + 4 < 30) draw_mouse_at(v, m, m->x + SCR_W);
    else if (m->x + 4 > SCR_W - 30) draw_mouse_at(v, m, m->x - SCR_W);
    cur_alpha = 0x80;

    if (show_hitbox && m->state != S_GONE && m->state != S_OUT) {
        Rect hit[3];
        const int n = game_rects(m, 0, hit);
        for (int k = 0; k < n; k++)
            outline(v, m->x + hit[k].ox, m->y + hit[k].oy, hit[k].w, hit[k].h, 0x00E436);
        if (m->state == S_ALIVE) {                                 /* agulha / pés */
            const float ax = m->facing > 0 ? m->x + 3 : m->x + 8 - (3 + 11);
            outline(v, ax, m->y + 6, 11, 2, 0xFF004D);
        }
    }
}

/* quem está na lava fica atrás dela; bots por baixo, humanos por cima (como no jogo web) */
static void draw_mice(const View *v, int plunging, int show_hitbox)
{
    const int n = game_nactive();
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n; i++) {
            const Mouse *m = &g_mice[i];
            if (plunging) { if (pass == 0 && m->state == S_PLUNGE) draw_mouse(v, m, show_hitbox); continue; }
            if (m->state == S_PLUNGE || (pass == 0) != (m->ctl < 0)) continue;
            draw_mouse(v, m, show_hitbox);
        }
}

/* agulha e asa soltas no nocaute: quadrilátero girado (a ordem dos vértices é a de uma tira de triângulos: TL, TR, BL, BR) */
static void draw_debris(const View *v)
{
    for (int i = 0; i < g_ndebris; i++) {
        const Debris *d = &g_debris[i];
        if (d->x < 0 || d->x > SCR_W) continue;
        float c[8]; int tw, th, cx, cy, w, h;
        const int a = (int)(fx_debris_corners(d, c, &tw, &th) * 0x80 + 0.5f);
        sprites_debris_cell(d->kind, d->look, &cx, &cy, &w, &h);
        const float X[4] = { v->ox + c[0] * SX, v->ox + c[2] * SX, v->ox + c[6] * SX, v->ox + c[4] * SX };   /* TL TR BL BR */
        const float Y[4] = { v->oy + c[1] * SY, v->oy + c[3] * SY, v->oy + c[7] * SY, v->oy + c[5] * SY };
        const float hb = uv_bias;                                  /* mesma correção do tsprite (detritos são 1:1) */
        gsKit_prim_quad_texture(v->gs, &tex_balloon,
            X[0], Y[0], (float)cx + hb, (float)cy + hb,
            X[1], Y[1], (float)(cx + w) + hb, (float)cy + hb,
            X[2], Y[2], (float)cx + hb, (float)(cy + h) + hb,
            X[3], Y[3], (float)(cx + w) + hb, (float)(cy + h) + hb,
            1, GS_SETREG_RGBAQ(0x80, 0x80, 0x80, a, 0x00));
    }
}

static void draw_rings(const View *v)
{
    for (int i = 0; i < game_nactive(); i++) {
        const Mouse *m = &g_mice[i];
        const int k = game_ring_frame(m);
        if (k < 0 || m->state == S_GONE || m->state == S_OUT) continue;
        fx_ring_draw(scenery_fill, (void *)v, (int)jsr(m->x + 4), (int)jsr(m->y + 4), k, sprites_body_color(m->look));
    }
}

static void draw_chevron5(const View *v, int x, int y, int up, int pal)      /* seta 5x3: ^ para pontos, v para vidas */
{
    static const char *U[3] = { "..X..", ".X.X.", "X...X" };
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 5; c++)
            if (U[up ? r : 2 - r][c] == 'X') rect(v, (float)(x + c), (float)(y + r), 1, 1, sprites_pal_rgb(pal));
}

static void draw_popups(const View *v)                             /* número que sobe e some: pontos (amarelo, ^) ou vidas restantes (branco, v) */
{
    for (int i = 0; i < g_npopups; i++) {
        const Popup *p = &g_popups[i];
        const Mouse *m = &g_mice[p->mouse];
        const float t = p->t, a = fminf(1.0f, 2 * (1 - t));
        char s[16];
        snprintf(s, sizeof s, "%d", p->val > 99 ? 99 : p->val);
        const int pal = p->white ? 7 : 10;
        const float w = (float)font_text_w(s, 8) + 6;                 /* seta (5 px) + 1 px de espaço + número */
        const float bx = (p->fixed ? p->x : m->x) + 4, by = p->fixed ? p->y : m->y;       /* ponto de referência do ratinho: x + 4 é o centro */
        const int x = (int)jsr(fminf(fmaxf(bx - w / 2, 0), SCR_W - w));
        const int y = (int)jsr(by - 20 - t * 10);
        cur_alpha = (int)(a * 0x80 + 0.5f);
        draw_chevron5(v, x, y + 3, !p->white, pal);
        draw_text(v, s, (float)(x + 6), (float)y, 8, pal);
        cur_alpha = 0x80;
    }
}

/* contagem final tremulante: 10 -> 1 (os últimos 10 s do modo tempo) */
static void draw_countdown(const View *v)
{
    if (g_phase != PH_PLAY || g_opts.mode != MODE_TIME || g_matchT <= 0 || g_matchT > 10) return;
    char s[16];
    snprintf(s, sizeof s, "%d", (int)ceilf(g_matchT));
    const float fr = 1 - (g_matchT - floorf(g_matchT)), amp = 0.5f + (1 - g_matchT / 10) * 2;
    const float ox = jsr((game_rndf() - 0.5f) * 2 * amp), oy = jsr((game_rndf() - 0.5f) * 2 * amp);
    const int px = 16 + (int)jsr(fr * 4);
    cur_alpha = 96;
    draw_text(v, s, jsr((SCR_W - font_text_w(s, px)) / 2.0f) + ox, jsr(SCR_H / 2.0f - px / 2.0f) + oy, px, 7);
    cur_alpha = 0x80;
}

/* ---------- HUD minimalista: relógio (modo tempo) e, embaixo, os números de cada ratinho na cor dele ---------- */
/* número na fonte Micro 5 (dígitos 3x5, 1 pixel entre eles), um retângulo por pixel; devolve a largura desenhada */
static int draw_micro(const View *v, const char *s, int x, int y, u32 rgb)
{
    int cx = x;
    for (int i = 0; s[i]; i++) {
        if (s[i] < '0' || s[i] > '9') continue;
        const int d = s[i] - '0';
        for (int r = 0; r < HUDFONT_H_PX; r++)
            for (int c = 0; c < HUDFONT_W[d]; c++)
                if (HUDFONT_ROWS[d][r] & (4 >> c)) rect(v, (float)(cx + c), (float)(y + r), 1, 1, rgb);
        cx += HUDFONT_W[d] + 1;
    }
    return cx - 1 - x;
}

/* coraçãozinho vermelho de 5x5, da altura dos dígitos */
static void draw_heart5(const View *v, int x, int y)
{
    static const char *H[5] = { "XX.XX", "XXXXX", "XXXXX", ".XXX.", "..X.." };
    for (int r = 0; r < 5; r++)
        for (int c = 0; c < 5; c++)
            if (H[r][c] == 'X') rect(v, (float)(x + c), (float)(y + r), 1, 1, sprites_pal_rgb(8));
}

static void draw_hud(const View *v)
{
    clip_top = (float)HUD_DY;                                       /* o texto pode cair na faixa acima do campo */
    int y = 4 + HUD_DY;
    if (g_opts.mode == MODE_TIME) {                                 /* o relógio fica como sempre foi, agora sem a tarja */
        const int t = g_matchT > 0 ? (int)ceilf(g_matchT) : 0;
        char ts[24];
        snprintf(ts, sizeof ts, "%d:%02d", t / 60, t % 60);
        const int low = t <= 10 && g_phase == PH_PLAY && ((int)floorf(g_clock * 3)) % 2 == 0;
        draw_text(v, ts, SAFE_X + 2, y, 8, low ? 8 : 7);
        y += 10;                                                    /* os pontos ficam embaixo do relógio */
    }
    /* Espaço fixo, como numa fonte monoespaçada: cada ratinho tem uma casa de 2 dígitos (máximo 99; 3+1+3 = 7 pixels) e as
       casas ficam a 9 pixels uma da outra, então 4 ratinhos ocupam 34 pixels, cabendo sob o relógio (35). No modo vidas
       a casa leva o coração (5) + 1 + 1 dígito (as vidas vão até 9): 9 pixels, a 11 uma da outra. Número alinhado à esquerda da casa. */
    const int pitch = g_opts.mode == MODE_TIME ? 9 : 11;
    for (int i = 0; i < game_nactive(); i++) {
        const Mouse *m = &g_mice[i];
        const int x = SAFE_X + 2 + i * pitch;
        char s[16];
        cur_alpha = m->state == S_OUT ? 38 : 0x80;
        const u32 rgb = sprites_pal_rgb(sprites_body_color(m->look));
        if (g_opts.mode == MODE_TIME) {
            snprintf(s, sizeof s, "%d", m->score > 99 ? 99 : m->score);
            draw_micro(v, s, x, y, rgb);
        } else {
            draw_heart5(v, x, y);
            snprintf(s, sizeof s, "%d", m->lives > 9 ? 9 : m->lives);
            draw_micro(v, s, x + 6, y, zero_life(m) ? sprites_pal_rgb(8) : rgb);       /* vida zero: número pisca em vermelho junto com o ratinho */
        }
    }
    cur_alpha = 0x80;
    clip_top = 0;
}

/* ---------- telas: início, pausa e fim de partida ---------- */
static void draw_overlay(const View *v)
{
    cur_alpha = 92;                                                /* 72% de preto sobre o jogo */
    rect(v, 0, 0, SCR_W, SCR_H, sprites_pal_rgb(0));
    cur_alpha = 0x80;
    const int blink_on = ((int)floorf(g_clock * 2)) % 2 == 0;
    char s[96];

    if (g_phase == PH_TITLE) {
        for (int sl = 0; sl < game_nactive(); sl++) {              /* ratinho de cada vaga ativa, com a origem do controle */
            const Mouse *m = &g_mice[sl];
            const int cx = 64 + sl * 64;
            int fx, fy;
            sprites_frame_cell(WING_MID, 0, EYES_OPEN, 0, &fx, &fy);
            tsprite(v, &tex_mouse[m->look], (float)(cx - 32), 34 + jsr(sinf(g_clock * 3 + sl) * 2), 48, 40,
                    (float)fx, (float)fy, (float)(fx + SPR_CW), (float)(fy + SPR_CH));
            if (m->ctl < 0) snprintf(s, sizeof s, "BOT"); else snprintf(s, sizeof s, "PAD %d", m->ctl + 1);
            draw_text(v, s, (float)(cx - (int)jsr(font_text_w(s, 8) / 2.0f)), 27, 8, m->ctl < 0 ? 13 : 7);
        }
        const char *T = "RATMOSPHERE";                             /* letras ondulando com atraso entre si */
        const int tx = (int)jsr((SCR_W - font_text_w(T, 16)) / 2.0f);
        for (int i = 0; T[i]; i++) {
            char ch[2] = { T[i], 0 };
            const float lx = (float)(tx + i * 17), ly = 86 + jsr(sinf(g_clock * 3 - i * 0.55f) * 4);
            draw_text(v, ch, lx, ly + 2, 16, 8);
            draw_text(v, ch, lx, ly, 16, 10);
        }
        char rows[4][40];
        const int n = g_opts.bots + 1;
        snprintf(rows[0], sizeof rows[0], "%d %s", n, n == 1 ? "JOGADOR" : "JOGADORES");
        snprintf(rows[1], sizeof rows[1], "MODO %s", g_opts.mode == MODE_TIME ? "TEMPO" : "VIDAS");
        if (g_opts.mode == MODE_TIME) snprintf(rows[2], sizeof rows[2], "%d MIN", g_opts.minutes);
        else snprintf(rows[2], sizeof rows[2], "%d VIDAS", g_opts.lives);
        snprintf(rows[3], sizeof rows[3], "FASE %d", g_opts.level + 1);
        for (int i = 0; i < 4; i++) {
            snprintf(s, sizeof s, "<  %.30s  >", rows[i]);
            draw_text_c(v, s, (float)(130 + i * 16), 8, i == g_menu_row ? 10 : 13);
        }
        if (blink_on) draw_text_c(v, "APERTE START PARA INICIAR", 194, 8, 7);
        draw_text_c(v, "SELECT ENTRA OU SAI", 208, 8, 13);
    } else if (g_phase == PH_PAUSED) {
        draw_text_c(v, "PAUSADO", 84, 16, 10);
        draw_text_c(v, "START CONTINUA", 116, 8, 7);
        draw_text_c(v, "SELECT VOLTA AO MENU", 132, 8, 13);
    } else {
        draw_text_c(v, g_over_title, 34, 8, 7);
        draw_text_c(v, g_over_msg, 52, 16, strstr(g_over_msg, "VENCEU") ? 11 : (strstr(g_over_msg, "PERDEU") || strstr(g_over_msg, "BOTS") ? 8 : 10));
        for (int i = 0; i < g_nresults; i++) {
            const Result *r = &g_results[i];
            const float y = (float)(94 + i * 16);
            const int col = r->me ? 10 : 7;
            mini_mouse(v, r->look, 96, y + 1);
            draw_text(v, GAME_COLOR_NAMES[r->look], 114, y, 8, col);
            snprintf(s, sizeof s, "%d", r->val);
            draw_text(v, s, (float)(228 - font_text_w(s, 8)), y, 8, col);
        }
        if (g_overT > 0.6f && blink_on) draw_text_c(v, "START REINICIA", 176, 8, 7);
        draw_text_c(v, "SELECT VOLTA AO MENU", 192, 8, 13);
    }
}

/* ---------- controle ---------- */
static u16 pad_buttons(int pl)
{
    if (lp_port[pl] < 0) return 0;                                 /* jogador sem controle */
    struct padButtonStatus st;
    if (padGetState(lp_port[pl], lp_slot[pl]) == PAD_STATE_STABLE && padRead(lp_port[pl], lp_slot[pl], &st)) return 0xFFFF ^ st.btns;
    return 0;                                                      /* desconectado: sem botões */
}

#if defined(DIAG_CORES) || defined(DIAG_UV)
/* ---------- teste de cores: borda e miolo por caminhos diferentes (variante DIAG_CORES) ----------
   Quadrados de 20x20: borda branca de 1 px, margem preta de 1 px e miolo de 16x16 nas cores do jogo.
   A: borda por retângulos, miolo por textura.   B: borda por textura, miolo por retângulo.
   C: tudo por retângulos (controle).             D: tudo por textura (controle). */
static GSTEXTURE tex_test;
static uint32_t test_pix[128 * 64] __attribute__((aligned(128)));
static const int TEST_PAL[8] = { 8, 9, 10, 11, 12, 13, 14, 7 };    /* vermelho, laranja, amarelo, verde, azul, lilás, rosa, branco */
static void test_build(void)
{
    for (int i = 0; i < 8; i++) {                                  /* miolos: 8 tiles sólidos de 16x16 na linha de cima */
        const uint32_t rgb = sprites_pal_rgb(TEST_PAL[i]);
        const uint32_t px = ((rgb >> 16) & 0xFF) | (((rgb >> 8) & 0xFF) << 8) | ((rgb & 0xFF) << 16) | 0x80000000u;
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) test_pix[y * 128 + i * 16 + x] = px;
    }
    for (int y = 0; y < 20; y++)                                   /* borda: anel branco de 1 px, interior transparente */
        for (int x = 0; x < 20; x++)
            test_pix[(32 + y) * 128 + x] = (x == 0 || y == 0 || x == 19 || y == 19) ? 0x80FFFFFFu : 0;
}
static void sq_border_rect(const View *v, int x, int y)
{
    rect(v, (float)x, (float)y, 20, 1, 0xFFFFFF); rect(v, (float)x, (float)(y + 19), 20, 1, 0xFFFFFF);
    rect(v, (float)x, (float)y, 1, 20, 0xFFFFFF); rect(v, (float)(x + 19), (float)y, 1, 20, 0xFFFFFF);
}
__attribute__((unused)) static void sq_border_tex(const View *v, int x, int y) { tsprite(v, &tex_test, (float)x, (float)y, 20, 20, 0, 32, 20, 52); }
__attribute__((unused)) static void sq_fill_rect(const View *v, int x, int y, int i) { rect(v, (float)(x + 2), (float)(y + 2), 16, 16, sprites_pal_rgb(TEST_PAL[i])); }
__attribute__((unused)) static void sq_fill_tex(const View *v, int x, int y, int i) { tsprite(v, &tex_test, (float)(x + 2), (float)(y + 2), 16, 16, (float)(i * 16), 0, (float)(i * 16 + 16), 16); }
#ifdef DIAG_CORES
static void draw_cores(const View *v)
{
    static const char *lab[4] = { "A BORDA RET  MIOLO TEX", "B BORDA TEX  MIOLO RET", "C TUDO RET (CONTROLE)", "D TUDO TEX (CONTROLE)" };
    draw_text(v, "TESTE DE CORES", SAFE_X, 12, 8, 7);
    for (int r = 0; r < 4; r++) {
        const int y = 40 + r * 46;
        draw_text(v, lab[r], SAFE_X, y - 11, 8, 6);
        for (int i = 0; i < 8; i++) {
            const int x = 32 + i * 32;
            if (r == 0)      { sq_border_rect(v, x, y); sq_fill_tex(v, x, y, i); }
            else if (r == 1) { sq_border_tex(v, x, y);  sq_fill_rect(v, x, y, i); }
            else if (r == 2) { sq_border_rect(v, x, y); sq_fill_rect(v, x, y, i); }
            else             { sq_border_tex(v, x, y);  sq_fill_tex(v, x, y, i); }
        }
    }
}
#endif

#ifdef DIAG_UV
/* ---------- teste de UV: o mesmo anel de 20x20 por sprite e por quad, com variações de UV, tamanho, posição e filtro ----------
   REF = anel por retângulos (o que deve aparecer). Cada linha tem um tipo de desenho; se algum cabe, é o que o PS2 real aceita. */
static GSTEXTURE tex_ring;
static uint32_t ring_pix[64 * 32] __attribute__((aligned(128)));
static void ring_build(void)
{
    for (int y = 0; y < 20; y++)
        for (int x = 0; x < 20; x++)
            ring_pix[y * 64 + x] = (x == 0 || y == 0 || x == 19 || y == 19) ? 0x80FFFFFFu : 0;
}
static void ring_quad(const View *v, GSTEXTURE *t, float x, float y, float w, float h, float u0, float v0, float u1, float v1)
{
    gsKit_prim_quad_texture(v->gs, t,
        v->ox + x * SX, v->oy + y * SY, u0, v0,
        v->ox + (x + w) * SX, v->oy + y * SY, u1, v0,
        v->ox + x * SX, v->oy + (y + h) * SY, u0, v1,
        v->ox + (x + w) * SX, v->oy + (y + h) * SY, u1, v1,
        1, GS_SETREG_RGBAQ(0x80, 0x80, 0x80, 0x80, 0x00));
}
static void draw_uv(const View *v)
{
    static const char *lab[9] = { "REF", "0", "+.5", "-.5", "+1", "-1", "21", "X.5", "LIN" };
    static const char *title[3] = { "SPRITE 128X64", "SPRITE 64X32", "QUAD 128X64" };
    uv_bias = 0;                                                    /* este teste mostra o comportamento cru, sem a correção */
    draw_text(v, "TESTE DE UV", SAFE_X, 12, 8, 7);
    GSTEXTURE lin128 = tex_test, lin64 = tex_ring;
    lin128.Filter = GS_FILTER_LINEAR; lin64.Filter = GS_FILTER_LINEAR;
    for (int r = 0; r < 3; r++) {
        const int y = 52 + r * 56;
        draw_text(v, title[r], SAFE_X, y - 12, 8, 6);
        GSTEXTURE *t = r == 1 ? &tex_ring : &tex_test;
        GSTEXTURE *tl = r == 1 ? &lin64 : &lin128;
        const float bu = 0, bv = r == 1 ? 0.0f : 32.0f;               /* onde o anel começa na textura */
        for (int i = 0; i < 9; i++) {
            const float x = 12.0f + i * 34;
            draw_text(v, lab[i], (int)x, y + 24, 8, 13);
            if (i == 0) { sq_border_rect(v, (int)x, y); continue; }
            float xx = x, yy = (float)y, w = 20, h = 20, du = 0, dv = 0, u1 = bu + 20, v1 = bv + 20;
            GSTEXTURE *tt = t;
            switch (i) {
                case 2: du = dv = 0.5f; break;
                case 3: du = dv = -0.5f; break;
                case 4: du = dv = 1.0f; break;
                case 5: du = dv = -1.0f; break;
                case 6: w = h = 21; u1 = bu + 21; v1 = bv + 21; break;
                case 7: xx += 0.5f; yy += 0.5f; break;
                case 8: tt = tl; break;
                default: break;
            }
            if (r == 2) ring_quad(v, tt, xx, yy, w, h, bu + du, bv + dv, u1 + du, v1 + dv);
            else tsprite(v, tt, xx, yy, w, h, bu + du, bv + dv, u1 + du, v1 + dv);
        }
    }
}
#endif
#endif                                                              /* DIAG_CORES || DIAG_UV */

#ifdef DIAG
/* ---------- tela de teste de vídeo (variante DIAG) ----------
 * Serve para separar defeito do jogo de defeito do vídeo da TV: toda cor aparece ao lado de linhas brancas de 1 pixel
 * nas bordas EXATAS. Na TV, se a cor passar das linhas (para qualquer lado), é o sinal analógico que a espalha. Se o
 * desenho por textura sair diferente do desenho por retângulos, é o GS. */
static void vline(const View *v, int x, int y0, int y1) { rect(v, (float)x, (float)y0, 1, (float)(y1 - y0), 0xFFFFFF); }

static void flat_balloon(const View *v, int x, int y, int s)     /* o mesmo balão (7x8), um retângulo por pixel */
{
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 7; i++) {
            const uint32_t c = g_balloon_atlas[j * BAL_ATLAS_W + i];
            if ((c >> 24) < 0x40) continue;
            rect(v, (float)(x + i * s), (float)(y + j * s), (float)s, (float)s, ((c & 255) << 16) | (((c >> 8) & 255) << 8) | ((c >> 16) & 255));
        }
}

static void draw_diag(const View *v)
{
    draw_text(v, "TESTE DE VIDEO", SAFE_X, 14, 8, 7);
    draw_text(v, "COR NAO PODE PASSAR DAS LINHAS", SAFE_X, 24, 8, 6);
    static const int pal[5] = { 8, 10, 11, 12, 14 };               /* vermelho, amarelo, verde, azul, rosa */
    for (int i = 0; i < 5; i++) {                                  /* A: cor chapada entre duas linhas brancas */
        const int x = 36 + i * 52;
        rect(v, (float)x, 44, 24, 16, sprites_pal_rgb(pal[i]));
        vline(v, x - 1, 40, 64);
        vline(v, x + 24, 40, 64);
    }
    {   /* A2: o mesmo balão 4x por textura com a coordenada U deslocada (em centésimos de texel), mais o de retângulos como referência */
        static const float off[5] = { -0.50f, -0.25f, 0.0f, 0.25f, 0.50f };
        static const char *lab[5] = { "-50", "-25", "0", "+25", "+50" };
        const int y = 68;
        for (int i = 0; i < 5; i++) {
            const int x = 20 + i * 40;
            tsprite(v, &tex_balloon, (float)x, (float)y, 28, 32, off[i], 0, 7 + off[i], 8);
            vline(v, x - 1, y - 4, y + 36); vline(v, x + 28, y - 4, y + 36);
            draw_text(v, lab[i], x, y + 36, 8, 13);
        }
        flat_balloon(v, 240, y, 4);
        vline(v, 239, y - 4, y + 36); vline(v, 268, y - 4, y + 36);
        draw_text(v, "RET", 240, y + 36, 8, 13);
    }
    {   /* B: balão 1x e 4x, por textura e por retângulos */
        const int y = 112;
        tsprite(v, &tex_balloon, 40, (float)y + 8, 7, 8, 0, 0, 7, 8);        vline(v, 39, y, y + 28); vline(v, 47, y, y + 28);
        flat_balloon(v, 80, y + 8, 1);                                       vline(v, 79, y, y + 28); vline(v, 87, y, y + 28);
        tsprite(v, &tex_balloon, 130, (float)y, 28, 32, 0, 0, 7, 8);         vline(v, 129, y - 4, y + 36); vline(v, 158, y - 4, y + 36);
        flat_balloon(v, 200, y, 4);                                          vline(v, 199, y - 4, y + 36); vline(v, 228, y - 4, y + 36);
        draw_text(v, "TEX", 130, y + 38, 8, 13); draw_text(v, "RET", 200, y + 38, 8, 13);
    }
    {   /* C: barras de cor lado a lado, com linhas brancas nas pontas */
        static const int bars[8] = { 7, 8, 9, 10, 11, 12, 13, 14 };
        for (int i = 0; i < 8; i++) rect(v, (float)(32 + i * 32), 176, 32, 20, sprites_pal_rgb(bars[i]));
        vline(v, 31, 172, 200); vline(v, 288, 172, 200);
    }
}
#endif

int main(void)
{
    SifInitRpc(0);
    init_pad();

    GSGLOBAL *gs = gsKit_init_global();
    gs->PrimAlphaEnable = GS_SETTING_ON;                           /* transparência dos sprites */
    gs->ZBuffering = GS_SETTING_OFF;                               /* desenhamos de trás para frente: economiza VRAM */
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
#if !defined(VIDEO_480I)
    gs->Interlace = GS_NONINTERLACED;                              /* 240p: sem entrelaçamento, 60 quadros completos por segundo */
    gs->Field = GS_FRAME;
#if defined(VIDEO_640X240)
    gs->Width = 640;
#else
    gs->Width = 320;
#endif
    gs->Height = 240;
#endif
    gsKit_init_screen(gs);
#ifndef NO_TV_ADJUST
#ifndef TV_SHIFT
#define TV_SHIFT 2                                             /* posição: pixels de jogo para a esquerda (negativo = direita) */
#endif
    /* AJUSTE DE TV DE TUBO (padrão em todos os modos; medido na TV do autor, sem efeito no PCSX2). O gsKit monta o
     * 240p com 2880 unidades de vídeo (VCK) de largura (9 VCK por pixel em 320), mais larga que o 4:3 quadrado
     * (2560 VCK = 8 por pixel), e a TV corta as laterais. Aqui a janela passa a ter 2560 VCK, centrada e deslocada
     * TV_SHIFT pixels de jogo (8 VCK cada) para a esquerda. No 480i o gsKit já usa 2560 VCK (4 por pixel de tela):
     * só o deslocamento muda, e o resultado é a mesma posição do 240p. */
    {
        const int vck = 8 / SX;                                    /* VCK por pixel de tela: 8 em 320, 4 em 640 */
        const int old_w = (int)gs->DW, new_w = vck * (int)gs->Width;
        gs->MagH = vck - 1;
        gs->StartX += (old_w - new_w) / 2 - TV_SHIFT * 8;
        gs->DW = new_w;
        gsKit_set_display_offset(gs, 0, 0);                        /* reescreve os registradores DISPLAY com os valores novos */
    }
#endif
    gsKit_set_primalpha(gs, GS_SETREG_ALPHA(0, 1, 0, 1, 0), 0);    /* mistura: Cs*As + Cd*(1-As) */

    sprites_build();
    scenery_build();                                               /* fundo + tiles da corrente (depois de sprites_build) */
    font_build();
    for (int i = 0; i < ATLAS_W * ATLAS_H; i++)                    /* silhueta branca: a cor sai da tintura por vértice */
        sil_white[i] = (g_mouse_sil[0][i] & 0xFF000000u) ? 0x80FFFFFFu : 0;
    FlushCache(0);
    for (int i = 0; i < NUM_LOOKS; i++) upload_texture(gs, &tex_mouse[i], g_mouse_atlas[i], ATLAS_W, ATLAS_H);
    upload_texture(gs, &tex_sil, sil_white, ATLAS_W, ATLAS_H);
    upload_texture(gs, &tex_balloon, g_balloon_atlas, BAL_ATLAS_W, BAL_ATLAS_H);
    upload_texture(gs, &tex_bg, g_bg_tex, BG_TEX_W, BG_TEX_H);
    upload_texture(gs, &tex_font, g_font_atlas, FONT_ATLAS_W, FONT_ATLAS_H);
#if defined(DIAG_CORES) || defined(DIAG_UV)
    test_build();
#ifdef DIAG_UV
    ring_build();
#endif
    FlushCache(0);
    upload_texture(gs, &tex_test, test_pix, 128, 64);
#ifdef DIAG_UV
    upload_texture(gs, &tex_ring, ring_pix, 64, 32);
#endif
#endif

    gsKit_mode_switch(gs, GS_ONESHOT);

    /* campo centrado; com faixa de HUD, o conjunto (faixa + campo) é que fica centrado e o campo desce HUD_STRIP linhas */
    View v = { gs, (gs->Width - SCR_W * SX) / 2, (gs->Height - (SCR_H + HUD_STRIP) * SY) / 2 + HUD_STRIP * SY };
    const float dt = gs->Mode == GS_MODE_PAL ? 1.0f / 50.0f : 1.0f / 60.0f;

    /* primeiro quadro na tela; o som sobe uma etapa por quadro, depois do flip */
    for (int k = 0; k < 2; k++) {
        gsKit_clear(gs, GS_SETREG_RGBAQ(0, 0, 0, 0x80, 0x00));
        draw_background(&v);
        draw_text_c(&v, "RATMOSPHERE", 96, 16, 10);
        draw_text_c(&v, "CARREGANDO...", 128, 8, 7);
        gsKit_queue_exec(gs);
        gsKit_sync_flip(gs);
    }
    init_audio();

    game_init(0x2F6E2B1u);
    g_opts.bots = 1; g_opts.mode = MODE_TIME; g_opts.minutes = 2; g_opts.lives = 3;    /* padrões do jogo web */
    for (int i = 0; i < GAME_MAX_MICE; i++) g_mice[i].ctl = -1;                        /* começa tudo bot: Start / Select dão o controle */
    game_to_title();

    u16 prev[NPADS] = { 0 };
    int show_hitbox = 0;
    int bg_level = g_opts.level;                                           /* fase que está pintada em tex_bg */

    for (;;) {
        Input pads[GAME_MAX_PADS];
        memset(pads, 0, sizeof pads);
        scan_pads();
        for (int p = 0; p < NPADS; p++) {
            const u16 btn = pad_buttons(p);
            const u16 edge = btn & ~prev[p];
            prev[p] = btn;

            if (edge & PAD_START) game_handle_start(p);
            if (edge & PAD_SELECT) {
                if (g_phase == PH_TITLE) game_toggle_join(p);
                else if (g_phase == PH_PAUSED || g_phase == PH_OVER) game_to_title();
                else show_hitbox = !show_hitbox;
            }
            if (g_phase == PH_TITLE) {
                if (edge & PAD_UP) game_menu_move(-1);
                if (edge & PAD_DOWN) game_menu_move(+1);
                if (edge & PAD_LEFT) game_menu_change(-1);
                if (edge & PAD_RIGHT) game_menu_change(+1);
            }
            int slot = game_pad_slot(p);
            if (slot < 0) slot = 0;
            pads[p] = game_make_input_for(slot, !!(btn & PAD_LEFT), !!(btn & PAD_RIGHT), !!(btn & PAD_UP), !!(btn & PAD_DOWN),
                                          !!(edge & (PAD_CROSS | PAD_CIRCLE)), !!(edge & (PAD_SQUARE | PAD_TRIANGLE)));
        }
        if (g_phase == PH_PLAY) game_step(pads, dt);
        else game_idle(dt);
        pump_audio();
#if defined(DIAG) || defined(DIAG_CORES) || defined(DIAG_UV)
        gsKit_clear(gs, GS_SETREG_RGBAQ(0, 0, 0, 0x80, 0x00));
#if defined(DIAG_UV)
        draw_uv(&v);
#elif defined(DIAG_CORES)
        draw_cores(&v);
#else
        draw_diag(&v);
#endif
        gsKit_queue_exec(gs);
        gsKit_sync_flip(gs);
        audio_advance();
        continue;
#endif

        if (bg_level != g_opts.level) {                                    /* trocou de fase: repinta o fundo e reenvia a textura (o quadro anterior já terminou) */
            bg_level = g_opts.level;
            scenery_build_bg();
            FlushCache(0);
            gsKit_texture_upload(gs, &tex_bg);
        }
        gsKit_clear(gs, GS_SETREG_RGBAQ(0, 0, 0, 0x80, 0x00));
        View sv = v;                                                       /* a cena treme quando alguém bate no chão */
        if (g_shake > 0) {
            sv.ox += (int)jsr((game_rndf() - 0.5f) * 3) * SX;
            sv.oy += (int)jsr((game_rndf() - 0.5f) * 3) * SY;
        }
        draw_background(&sv);
        if (g_phase != PH_TITLE) draw_mice(&sv, 1, show_hitbox);           /* quem cai na lava fica atrás dela */
        draw_lava(&sv);
        draw_chains(&sv);
        draw_slime(&sv);
        if (g_phase != PH_TITLE) draw_mice(&sv, 0, show_hitbox);
        draw_debris(&sv);
        draw_rings(&sv);
        draw_popups(&sv);
        fx_draw(scenery_fill, &sv);                                        /* partículas por cima de tudo */
        if (g_phase != PH_PLAY) draw_overlay(&v);
        draw_countdown(&v);
        draw_hud(&v);

        gsKit_queue_exec(gs);
        gsKit_sync_flip(gs);
        audio_advance();                                                   /* depois do flip: o texto do passo ja esta na tela */
    }
    return 0;
}
