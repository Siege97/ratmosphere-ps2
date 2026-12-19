#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "softgs.h"
#include "audsrv.h"

#define FBW 640
#define FBH 448
static u8 fb[FBH][FBW][3];
static GSGLOBAL g_gs = { FBW, FBH, GS_MODE_NTSC, 0, 1, GS_INTERLACED, GS_FIELD, 8, 2880, 492 };   /* o main.c pode trocar Width/Height (240p) */
int softgs_frame;
u16 (*softgs_pad)(int, int, int);
int softgs_tap[2];
int softgs_present[2][4] = { { 1, 1, 1, 1 }, { 1, 1, 1, 1 } };
int softgs_mtap_loaded = 1;
void (*softgs_on_frame)(int);
int softgs_vram_used;
int softgs_audio_underruns;
unsigned char audsrv_irx[16];
unsigned int size_audsrv_irx = 16;
unsigned char freesd_irx[16];
unsigned int size_freesd_irx = 16;

/* audsrv simulado: buffer circular de 16 KB que o "hardware" esvazia a cada quadro (48000 Hz / 60 = 800 amostras estéreo) */
#define AUD_CAP 16384
static unsigned char aud_buf[AUD_CAP];
static int aud_fill, aud_started;
static int16_t *aud_rec;                                   /* gravação do canal esquerdo */
static int aud_rec_n, aud_rec_cap = 48000 * 30;

int SifExecModuleBuffer(void *p, u32 n, u32 a, const char *args, int *r) { (void)p; (void)n; (void)a; (void)args; if (r) *r = 0; return 7; }   /* id do módulo > 0, residente */
int audsrv_init(void) { aud_rec = calloc(aud_rec_cap, sizeof(int16_t)); return 0; }
int audsrv_set_format(audsrv_fmt_t *f) { return f->freq == 48000 && f->bits == 16 && f->channels == 2 ? 0 : -1; }
int audsrv_set_volume(int v) { (void)v; return 0; }
int audsrv_available(void) { return AUD_CAP - aud_fill; }
int audsrv_play_audio(const char *data, int len)
{
    if (len > AUD_CAP - aud_fill) len = AUD_CAP - aud_fill;
    memcpy(aud_buf + aud_fill, data, len);
    aud_fill += len;
    aud_started = 1;
    return len;
}
static void aud_consume_frame(void)
{
    const int need = 800 * 4;
    int16_t frame[800 * 2];
    memset(frame, 0, sizeof frame);
    if (aud_fill >= need) { memcpy(frame, aud_buf, need); memmove(aud_buf, aud_buf + need, aud_fill - need); aud_fill -= need; }
    else if (aud_started && softgs_frame > 3) softgs_audio_underruns++;
    if (aud_rec && aud_rec_n + 800 <= aud_rec_cap) for (int i = 0; i < 800; i++) aud_rec[aud_rec_n++] = frame[2 * i];
}
static void wr32(FILE *f, u32 v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); fputc((v >> 16) & 255, f); fputc(v >> 24, f); }
int softgs_audio_wav(const char *path, int *peak)
{
    int p = 0;
    for (int i = 0; i < aud_rec_n; i++) { int v = aud_rec[i] < 0 ? -aud_rec[i] : aud_rec[i]; if (v > p) p = v; }
    if (peak) *peak = p;
    FILE *f = fopen(path, "wb");
    if (!f || !aud_rec) return -1;
    fwrite("RIFF", 1, 4, f); wr32(f, 36 + aud_rec_n * 2); fwrite("WAVEfmt ", 1, 8, f);
    wr32(f, 16); fputc(1, f); fputc(0, f); fputc(1, f); fputc(0, f); wr32(f, 48000); wr32(f, 96000); fputc(2, f); fputc(0, f); fputc(16, f); fputc(0, f);
    fwrite("data", 1, 4, f); wr32(f, aud_rec_n * 2);
    fwrite(aud_rec, 2, aud_rec_n, f);
    fclose(f);
    return 0;
}

void *_gp;
static void (*thread_fn)(void *);
int CreateThread(ee_thread_t *t) { thread_fn = (void (*)(void *))t->func; return 1; }
int StartThread(int id, void *arg) { (void)id; thread_fn(arg); return 0; }   /* no PC a thread roda na hora */
void ExitDeleteThread(void) {}
int sbv_patch_enable_lmb(void) { return 0; }
int SifLoadModule(const char *a, int b, void *c) { (void)b; (void)c; return (strstr(a, "MTAPMAN") && !softgs_mtap_loaded) ? -1 : 0; }
int mtapInit(void) { return 1; }
int mtapPortOpen(int p) { (void)p; return 1; }
int mtapGetConnection(int p) { return softgs_tap[p]; }
int padPortClose(int p, int s) { (void)p; (void)s; return 1; }
void SifInitRpc(int a) { (void)a; }
void FlushCache(int a) { (void)a; }
int padInit(int a) { (void)a; return 0; }
int padPortOpen(int a, int b, void *c) { (void)a; (void)b; (void)c; return 1; }
int padGetState(int p, int s) { return (s == 0 || softgs_tap[p]) && softgs_present[p][s] ? PAD_STATE_STABLE : PAD_STATE_DISCONN; }
int padRead(int port, int slot, struct padButtonStatus *st)
{
    const u16 pressed = softgs_pad ? softgs_pad(softgs_frame, port, slot) : 0;
    st->btns = (u16)(0xFFFF ^ pressed);                    /* o hardware devolve ativo em zero */
    return 1;
}
GSGLOBAL *gsKit_init_global(void) { return &g_gs; }
void dmaKit_init(int a, int b, int c, int d, int e, int f) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; }
void dmaKit_chan_init(int a) { (void)a; }
/* contas de gsKit_init_screen (NTSC), conferidas no gsInit.c do gsKit: janela padrão 2880 VCK, início 492 */
void gsKit_init_screen(GSGLOBAL *g)
{
    g->StartX = 492; g->DW = 2880;
    g->MagH = g->DW / g->Width - 1;
    g->StartX += (g->DW - (g->MagH + 1) * g->Width) / 2;
    g->DW = (g->MagH + 1) * g->Width;
}
int softgs_display_w;                                         /* largura (VCK) da janela de vídeo configurada */
int softgs_start_x;                                           /* início horizontal (VCK) da janela de vídeo */
void gsKit_set_display_offset(GSGLOBAL *g, int x, int y) { (void)x; (void)y; softgs_display_w = g->DW; softgs_start_x = g->StartX; }
void gsKit_mode_switch(GSGLOBAL *g, int m) { (void)g; (void)m; }
void gsKit_queue_exec(GSGLOBAL *g) { (void)g; }
void gsKit_set_primalpha(GSGLOBAL *g, unsigned long a, int b) { (void)g; (void)a; (void)b; }
u32 gsKit_texture_size(int w, int h, int psm) { (void)psm; return (u32)(w * h * 4); }
u32 gsKit_vram_alloc(GSGLOBAL *g, u32 size, int t) { (void)g; (void)t; softgs_vram_used += (int)size; return 0; }
void gsKit_texture_upload(GSGLOBAL *g, GSTEXTURE *t) { (void)g; (void)t; }

void gsKit_clear(GSGLOBAL *g, u32 c)
{
    (void)g;
    for (int y = 0; y < g_gs.Height; y++) for (int x = 0; x < g_gs.Width; x++) { fb[y][x][0] = c & 255; fb[y][x][1] = (c >> 8) & 255; fb[y][x][2] = (c >> 16) & 255; }
}

/* mistura: cor da fonte * alfa + destino * (1 - alfa); alfa 0x80 = opaco */
static void blend(int x, int y, int r, int g, int b, int a)
{
    if (x < 0 || y < 0 || x >= g_gs.Width || y >= g_gs.Height) return;
    if (a > 128) a = 128;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    u8 *d = fb[y][x];
    d[0] = (u8)((r * a + d[0] * (128 - a)) / 128);
    d[1] = (u8)((g * a + d[1] * (128 - a)) / 128);
    d[2] = (u8)((b * a + d[2] * (128 - a)) / 128);
}

void gsKit_prim_sprite(GSGLOBAL *g, float x0, float y0, float x1, float y1, int z, u32 c)
{
    (void)g; (void)z;
    const int a = (int)(c >> 24);
    for (int y = (int)floorf(y0 + 0.5f); y < (int)floorf(y1 + 0.5f); y++)
        for (int x = (int)floorf(x0 + 0.5f); x < (int)floorf(x1 + 0.5f); x++)
            blend(x, y, c & 255, (c >> 8) & 255, (c >> 16) & 255, a);
}

static int texel(const GSTEXTURE *t, float u, float v, u32 *out)
{
    int tx = (int)floorf(u), ty = (int)floorf(v);
    if (tx < 0) tx = 0;
    if (ty < 0) ty = 0;
    if (tx >= t->Width) tx = t->Width - 1;
    if (ty >= t->Height) ty = t->Height - 1;
    *out = ((const u32 *)t->Mem)[ty * t->Width + tx];
    return 1;
}

static void put_tex(const GSTEXTURE *t, int x, int y, float u, float v, u32 c)
{
    u32 tx;
    texel(t, u, v, &tx);
    const int ta = (int)(tx >> 24);
    if (!ta) return;
    const int vr = c & 255, vg = (c >> 8) & 255, vb = (c >> 16) & 255, va = (int)(c >> 24);
    blend(x, y, (int)(tx & 255) * vr / 128, (int)((tx >> 8) & 255) * vg / 128, (int)((tx >> 16) & 255) * vb / 128, ta * va / 128);
}

void gsKit_prim_sprite_texture(GSGLOBAL *g, GSTEXTURE *t, float x0, float y0, float u0, float v0,
                               float x1, float y1, float u1, float v1, int z, u32 c)
{
    (void)g; (void)z;
    const int ya = (int)floorf(y0 + 0.5f), yb = (int)floorf(y1 + 0.5f), xa = (int)floorf(x0 + 0.5f), xb = (int)floorf(x1 + 0.5f);
    for (int y = ya; y < yb; y++)
        for (int x = xa; x < xb; x++) {
            /* modelo do GS real: sem a correção de meio pixel em UV a leitura cai 1 texel antes (ver teste de UV);
               o recuo de 0,75 pixel reproduz as fotos do PS2 para deslocamentos 0 e +0,5 */
            const float fu = (x - 0.25f - x0) / (x1 - x0), fv = (y - 0.25f - y0) / (y1 - y0);
            put_tex(t, x, y, u0 + (u1 - u0) * fu, v0 + (v1 - v0) * fv, c);
        }
}

static float edge(float ax, float ay, float bx, float by, float px, float py) { return (bx - ax) * (py - ay) - (by - ay) * (px - ax); }

static void tri(GSTEXTURE *t, const float X[3], const float Y[3], const float U[3], const float V[3], u32 c)
{
    const float area = edge(X[0], Y[0], X[1], Y[1], X[2], Y[2]);
    if (fabsf(area) < 1e-6f) return;
    float minx = fminf(X[0], fminf(X[1], X[2])), maxx = fmaxf(X[0], fmaxf(X[1], X[2]));
    float miny = fminf(Y[0], fminf(Y[1], Y[2])), maxy = fmaxf(Y[0], fmaxf(Y[1], Y[2]));
    for (int y = (int)floorf(miny); y <= (int)ceilf(maxy); y++)
        for (int x = (int)floorf(minx); x <= (int)ceilf(maxx); x++) {
            const float px = x + 0.5f, py = y + 0.5f;
            const float w0 = edge(X[1], Y[1], X[2], Y[2], px, py) / area, w1 = edge(X[2], Y[2], X[0], Y[0], px, py) / area, w2 = 1 - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            put_tex(t, x, y, w0 * U[0] + w1 * U[1] + w2 * U[2], w0 * V[0] + w1 * V[1] + w2 * V[2], c);
        }
}

void gsKit_prim_quad_texture(GSGLOBAL *g, GSTEXTURE *t, float x1, float y1, float u1, float v1, float x2, float y2, float u2, float v2,
                             float x3, float y3, float u3, float v3, float x4, float y4, float u4, float v4, int z, u32 c)
{
    (void)g; (void)z;
    const float XA[3] = { x1, x2, x3 }, YA[3] = { y1, y2, y3 }, UA[3] = { u1, u2, u3 }, VA[3] = { v1, v2, v3 };
    const float XB[3] = { x2, x3, x4 }, YB[3] = { y2, y3, y4 }, UB[3] = { u2, u3, u4 }, VB[3] = { v2, v3, v4 };
    tri(t, XA, YA, UA, VA, c);
    tri(t, XB, YB, UB, VB, c);
}

void gsKit_sync_flip(GSGLOBAL *g)
{
    (void)g;
    if (softgs_on_frame) softgs_on_frame(softgs_frame);
    aud_consume_frame();
    softgs_frame++;
}

/* ---- PNG sem compressão (blocos "stored"), só para inspecionar as capturas ---- */
static u32 crc_table[256];
static u32 crc32_update(u32 crc, const u8 *p, size_t n)
{
    if (!crc_table[1]) for (u32 i = 0; i < 256; i++) { u32 c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; crc_table[i] = c; }
    crc = ~crc;
    while (n--) crc = crc_table[(crc ^ *p++) & 255] ^ (crc >> 8);
    return ~crc;
}
static void be32(u8 *p, u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void chunk(FILE *f, const char *type, const u8 *data, u32 len)
{
    u8 h[8]; be32(h, len); memcpy(h + 4, type, 4);
    fwrite(h, 1, 8, f);
    if (len) fwrite(data, 1, len, f);
    u8 *tmp = malloc(len + 4);                              /* o CRC cobre tipo + dados */
    memcpy(tmp, type, 4);
    if (len) memcpy(tmp + 4, data, len);
    u8 c[4]; be32(c, crc32_update(0, tmp, len + 4));
    free(tmp);
    fwrite(c, 1, 4, f);
}

int softgs_pixel(int x, int y, u8 rgb[3])
{
    if (x < 0 || y < 0 || x >= g_gs.Width || y >= g_gs.Height) return 0;
    memcpy(rgb, fb[y][x], 3);
    return 1;
}

int softgs_dump_png(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    static const u8 sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    fwrite(sig, 1, 8, f);
    u8 ihdr[13]; be32(ihdr, g_gs.Width); be32(ihdr + 4, g_gs.Height); ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = ihdr[11] = ihdr[12] = 0;
    chunk(f, "IHDR", ihdr, 13);
    const int W_ = g_gs.Width, H_ = g_gs.Height;
    const size_t raw_len = (size_t)H_ * (1 + W_ * 3);
    u8 *raw = malloc(raw_len);
    for (int y = 0; y < H_; y++) { raw[y * (1 + W_ * 3)] = 0; memcpy(raw + y * (1 + W_ * 3) + 1, fb[y], (size_t)W_ * 3); }
    size_t nblk = (raw_len + 65534) / 65535, zlen = 2 + nblk * 5 + raw_len + 4;
    u8 *z = malloc(zlen), *q = z;
    *q++ = 0x78; *q++ = 0x01;
    u32 a = 1, b = 0;
    for (size_t i = 0; i < raw_len; i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
    for (size_t off = 0; off < raw_len; off += 65535) {
        const size_t n = raw_len - off < 65535 ? raw_len - off : 65535;
        *q++ = off + n >= raw_len; *q++ = n & 255; *q++ = n >> 8; *q++ = ~n & 255; *q++ = (~n >> 8) & 255;
        memcpy(q, raw + off, n); q += n;
    }
    be32(q, (b << 16) | a); q += 4;
    chunk(f, "IDAT", z, (u32)(q - z));
    chunk(f, "IEND", NULL, 0);
    free(raw); free(z); fclose(f);
    return 0;
}
