/*
 * GS por software: implementa a parte do gsKit/libpad usada pelo main.c, para compilar e rodar o main.c de verdade no PC
 * e gerar capturas de tela (PNG). Não é o hardware: a mistura de alfa e a modulação seguem o modo configurado no main.c
 * (Cs*As + Cd*(1-As), cor = textura * vértice / 0x80), com amostragem "nearest".
 */
#ifndef SOFTGS_H
#define SOFTGS_H
#include <stdint.h>
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;

typedef struct { int Width, Height, Mode, PrimAlphaEnable, ZBuffering, Interlace, Field, MagH, DW, StartX; } GSGLOBAL;
typedef struct { int Width, Height, PSM, Filter; void *Mem; u32 Vram; } GSTEXTURE;
struct padButtonStatus { u16 btns; };

#define GS_INTERLACED 0
#define GS_NONINTERLACED 1
#define GS_FIELD 0
#define GS_FRAME 1
#define GS_MODE_NTSC 2
#define GS_MODE_PAL 3
#define GS_ONESHOT 0
#define GS_PSM_CT32 0
#define GS_FILTER_NEAREST 0
#define GS_FILTER_LINEAR 1
#define GS_SETTING_ON 1
#define GS_SETTING_OFF 0
#define GSKIT_ALLOC_USERBUFFER 1
#define D_CTRL_RELE_OFF 0
#define D_CTRL_MFD_OFF 0
#define D_CTRL_STS_UNSPEC 0
#define D_CTRL_STD_OFF 0
#define D_CTRL_RCYC_8 0
#define DMA_CHANNEL_GIF 2
#define PAD_STATE_STABLE 6
#define PAD_STATE_DISCONN 0
#define PAD_SELECT 0x0001
#define PAD_START 0x0008
#define PAD_UP 0x0010
#define PAD_RIGHT 0x0020
#define PAD_DOWN 0x0040
#define PAD_LEFT 0x0080
#define PAD_TRIANGLE 0x1000
#define PAD_CIRCLE 0x2000
#define PAD_CROSS 0x4000
#define PAD_SQUARE 0x8000
#define GS_SETREG_RGBAQ(r, g, b, a, q) ((u32)(r) | ((u32)(g) << 8) | ((u32)(b) << 16) | ((u32)(a) << 24))
#define GS_SETREG_ALPHA(a, b, c, d, e) 0

typedef struct { void *func, *stack; int stack_size; void *gp_reg; int initial_priority, attr, option; } ee_thread_t;
int CreateThread(ee_thread_t *); int StartThread(int, void *); void ExitDeleteThread(void); int sbv_patch_enable_lmb(void);
extern void *_gp;
int SifLoadModule(const char *, int, void *); int SifExecModuleBuffer(void *, u32, u32, const char *, int *); void SifInitRpc(int); void FlushCache(int);
int padInit(int); int padPortOpen(int, int, void *); int padGetState(int, int); int padRead(int, int, struct padButtonStatus *);
GSGLOBAL *gsKit_init_global(void); void dmaKit_init(int, int, int, int, int, int); void dmaKit_chan_init(int);
void gsKit_init_screen(GSGLOBAL *); void gsKit_mode_switch(GSGLOBAL *, int);
void gsKit_prim_sprite(GSGLOBAL *, float, float, float, float, int, u32);
void gsKit_clear(GSGLOBAL *, u32); void gsKit_queue_exec(GSGLOBAL *); void gsKit_sync_flip(GSGLOBAL *);
u32 gsKit_vram_alloc(GSGLOBAL *, u32, int); u32 gsKit_texture_size(int, int, int); void gsKit_texture_upload(GSGLOBAL *, GSTEXTURE *);
void gsKit_set_primalpha(GSGLOBAL *, unsigned long, int);
void gsKit_prim_sprite_texture(GSGLOBAL *, GSTEXTURE *, float, float, float, float, float, float, float, float, int, u32);
void gsKit_prim_quad_texture(GSGLOBAL *, GSTEXTURE *, float, float, float, float, float, float, float, float,
                             float, float, float, float, float, float, float, float, int, u32);

/* ganchos do teste */
extern int softgs_frame;                                    /* quadro atual (incrementa a cada sync_flip) */
extern u16 (*softgs_pad)(int frame, int port, int slot);    /* botões apertados (máscara PAD_*) */
extern int softgs_tap[2];                                   /* multitap ligado em cada porta */
extern int softgs_present[2][4];                            /* controle conectado em [porta][slot] (slots 1..3 só valem com multitap) */
void gsKit_set_display_offset(GSGLOBAL *g, int x, int y);
int mtapInit(void); int mtapPortOpen(int p); int mtapGetConnection(int p); int padPortClose(int p, int s);
extern int softgs_mtap_loaded;                              /* MTAPMAN carrega? (1 por padrão) */
extern void (*softgs_on_frame)(int frame);                  /* chamado ao terminar cada quadro */
int softgs_pixel(int x, int y, u8 rgb[3]);                    /* pixel do quadro atual (0 se fora da tela) */
int softgs_dump_png(const char *path);                      /* salva o quadro atual */
extern int softgs_vram_used;                                /* bytes de textura alocados */
extern int softgs_audio_underruns;                          /* quadros em que o buffer de áudio esvaziou (depois do 3º) */
int softgs_audio_wav(const char *path, int *peak);           /* salva o que o jogo enviou ao audsrv (canal esquerdo, mono) */
#endif
