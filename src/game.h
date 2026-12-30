/*
 * Ratmosphere - lógica do jogo (sem dependências de PS2: compila em qualquer C99).
 * Port de web/ratmosphere-alpha-0.133.html: física, colisões, bots, combate, pontuação, modos e menu.
 * Unidades: pixels do jogo (tela 320x224, 4:3 com pixels 2x inteiros) e segundos.
 */
#ifndef GAME_H
#define GAME_H

#define SCR_W 320            /* o jogo web tem 256: a fase original fica no centro (+32 px) e ganha 32 px de cada lado */
#define SCR_H 224
#define MAX_SOLIDS 160
#define GAME_MAX_MICE 4              /* azul, rosa, laranja, verde */
#define GAME_MAX_PADS 4
#define GAME_GRAVITY 285.0f          /* px/s^2 (também usada pelos detritos) */

typedef enum { T_WALL, T_BRICK, T_RUBBER, T_SPIKE, T_CHAIN } SolidType;

typedef struct {
    float x, y, w, h;
    SolidType t;
    float flash;                 /* borracha: tempo restante do "achatar" */
    int hit_on;                  /* corrente: animação de onda */
    float hit_t0, hit_amp;
    int hit_dir;                 /* corrente pendurada: lado do balanço (+1 direita, -1 esquerda) */
    int lock;                    /* corrente pendurada: bloco (cadeado) na ponta; quem bate nele fica atordoado */
} Solid;

typedef enum { S_ALIVE, S_FALLING, S_DOWN, S_GONE, S_PLUNGE, S_OUT } MState;

typedef struct {
    float x, y, vx, vy;
    int facing;                  /* -1 ou +1 */
    int grounded;
    MState state;
    float downT, blink, flapT, flapCd, cen;
    int balloons[2];
    float dashT, dashCd, dashReload, chainHeat;
    float stun;                  /* atordoado: ignora os controles enquanto > 0 (s) */
    int dashUsed, dashV, dashU, dashDir;
    int plopped;
    float walkT;                 /* tempo andando no chão (anima as pernas) */
    int ba_cl, ba_cd, ba_pl, ba_pd;   /* balões balançam: atual (c) e anterior (p), esquerda/baixo */
    int bc;                      /* cor dos balões (índice da paleta) */
    float sinkT;                 /* intervalo das bolhas enquanto afunda na lava */
    int ring_on;                 /* anel de recarga do dash em andamento */
    float ring_t0;

    /* partida */
    int look;                    /* 0 azul, 1 rosa, 2 laranja, 3 verde (= vaga) */
    int ctl;                     /* controle humano (índice do pad) ou -1 = bot */
    int score, lives, out;
    int lastAtk;                 /* vaga de quem estourou o último balão (-1 = ninguém) */
    float lastAtkT;
    float stabCd, bumpCd;
    float aiT; int aiDir; float aiTgt; int aiChase;
    int hist[2];                 /* últimos pontos de nascimento */
    int landType;                /* tipo do sólido em que pousou por último (SolidType) */
} Mouse;

typedef struct {
    int dir;                     /* -1, 0, +1 */
    int flap;                    /* pressionou bater asas neste quadro */
    int dash;                    /* dash horizontal: -1/+1, 0 = não */
    int dashY;                   /* dash para baixo */
    int dashU;                   /* dash para cima */
} Input;

enum { R_BODY = 0, R_BAL = 1 };
typedef struct { int kind, i; float ox, oy, w, h; } Rect;

typedef enum { PH_TITLE, PH_PLAY, PH_PAUSED, PH_OVER } Phase;
enum { MODE_TIME = 0, MODE_LIVES = 1 };
typedef struct { int bots, mode, minutes, lives, level; } Opts;   /* level: 0 = fase 1, 1 = fase 2 */
#define GAME_NUM_LEVELS 2
typedef struct { int look; int val; int me; int alive; } Result;
typedef struct { int mouse; float t; int val, white, fixed; float x, y; } Popup;   /* número que sobe e some: pontuação atual (amarelo, segue quem pontuou) ou vidas restantes (branco, parado onde caiu) */

extern Solid g_solids[MAX_SOLIDS];
extern int g_nsolids;
extern Solid g_pits[2];
extern int g_npits;            /* buracos de lava da fase atual (a fase 2 não tem) */
void game_set_level(int n);    /* troca de fase: refaz sólidos, buracos e pontos de nascimento e reinicia a partida */
int game_spawn_count(void);
void game_spawn_get(int i, float *x, float *y);
extern Mouse g_mice[GAME_MAX_MICE];
#define g_mouse (g_mice[0])          /* atalho: o ratinho do jogador 1 */
extern float g_clock;
extern float g_shake;          /* tempo restante do tremor de tela (batida no chão) */
float game_rndf(void);         /* aleatório [0,1) */

extern Phase g_phase;
extern Opts g_opts;
extern float g_matchT, g_simT, g_overT;
extern int g_menu_row;
extern Result g_results[GAME_MAX_MICE];
extern int g_nresults;
extern char g_over_title[32], g_over_msg[40];
extern Popup g_popups[8];
extern int g_npopups;
extern const char *const GAME_COLOR_NAMES[GAME_MAX_MICE];    /* AZUL, ROSA, LARANJA, VERDE */

/* efeitos sonoros: a lógica só registra eventos (mesmos pontos e condições do jogo web); quem toca é o audio.c */
typedef enum {
    SFX_NONE, SFX_FLAP, SFX_LAND, SFX_BONK, SFX_POP, SFX_DASH, SFX_CHAIN, SFX_POINT, SFX_BOING, SFX_SLAP, SFX_SLAP_SOFT,
    SFX_PLOP, SFX_PLUNGE_FALL, SFX_TICK, SFX_ALARM, SFX_WIN, SFX_LOSE, SFX_RECHARGE,
    SFX_MENU_MOVE, SFX_MENU_PLAYERS, SFX_MENU_MODE, SFX_MENU_VALUE, SFX_JOIN, SFX_LEAVE, SFX_PAUSE, SFX_RESUME,
    SFX_COUNT
} Sfx;
#define SFX_QUEUE 64
typedef struct { int id, arg; } SfxEvent;
extern SfxEvent g_sfx[SFX_QUEUE];
extern int g_nsfx;             /* quem consome zera depois de ler */

/* Inicializa a fase e a partida (fase PLAY, 1 ratinho humano no pad 0, sem bots, modo tempo 5 min).
   O jogo real chama game_to_title() em seguida. */
void game_init(unsigned seed);
int game_nactive(void);                                   /* ratinhos em jogo = bots + 1 */
void game_respawn(void);                                  /* renasce o ratinho 0 */
/* pads[i] = entrada do controle i (usada pelos ratinhos humanos com ctl == i); bots usam a IA */
void game_step(const Input pads[GAME_MAX_PADS], float dt);
void game_pop_one(void);                                  /* estoura um balão do ratinho 0 (depuração) */

/* fluxo da partida (menu / pausa / fim) */
void game_to_title(void);
void game_start(int pad);                                 /* pad que apertou Start (ou -1) */
void game_handle_start(int pad);                          /* inicia, pausa, continua ou reinicia */
void game_idle(float dt);                                  /* fora de jogo (menu, pausa, fim): avança o relógio de animação e o tempo da tela de fim */
void game_menu_move(int d);                               /* linha do menu */
void game_menu_change(int d);                             /* valor da linha: jogadores / modo / tempo ou vidas */
void game_toggle_join(int pad);                           /* Select na tela inicial: entra ou sai do jogo */
int game_pad_slot(int pad);                               /* vaga do ratinho controlado por esse pad, ou -1 */

/* Converte botões em Input (dash usa a direção segurada, ou a direção atual do ratinho 0 se nenhuma). */
Input game_make_input(int left, int right, int up, int down, int flap_edge, int dash_edge);
Input game_make_input_for(int slot, int left, int right, int up, int down, int flap_edge, int dash_edge);

/* Retângulos do ratinho: corpo + balões. scenery=1 -> caixas de colisão com o cenário (50% menores). */
int game_rects(const Mouse *m, int scenery, Rect out[3]);
/* Deslocamento vertical (px) da animação de onda de um elo de corrente. */
int game_chain_dy(const Solid *c);                   /* corrente do teto: sobe e desce */
int game_chain_dx(const Solid *c);                   /* corrente pendurada (y > 0): balança de lado */
void game_chain_wave(const Solid *src, float x0, float mx);   /* onda de uma batida (ver chainWave no jogo web) */

/* Animação (para o desenho) */
int game_balx(const Mouse *m, int i);          /* x do balão i em relação ao ratinho */
int game_wing_frame(const Mouse *m);           /* 0 mid, 1 up, 2 down */
int game_ring_frame(const Mouse *m);           /* quadro do anel de recarga (0..2) ou -1 */
int game_legs(const Mouse *m);                 /* 0 ou 1 */
int game_idle_blink(const Mouse *m, int look); /* 1 se está piscando os olhos (parado no chão) */

#endif
