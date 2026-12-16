/*
 * Ratmosphere - lógica do jogo (sem dependências de PS2: compila em qualquer C99).
 * Port de web/ratmosphere-alpha-0.133.html (stepMouse, flap, dash, colisões, balões).
 * Unidades: pixels do jogo (tela 256x224) e segundos.
 */
#ifndef GAME_H
#define GAME_H

#define SCR_W 256
#define SCR_H 224
#define MAX_SOLIDS 64
#define GAME_GRAVITY 285.0f      /* px/s^2 (também usada pelos detritos) */

typedef enum { T_WALL, T_BRICK, T_RUBBER, T_SPIKE, T_CHAIN } SolidType;

typedef struct {
    float x, y, w, h;
    SolidType t;
    float flash;                 /* borracha: tempo restante do "achatar" */
    int hit_on;                  /* corrente: animação de onda */
    float hit_t0, hit_amp;
} Solid;

typedef enum { S_ALIVE, S_FALLING, S_DOWN, S_GONE, S_PLUNGE } MState;

typedef struct {
    float x, y, vx, vy;
    int facing;                  /* -1 ou +1 */
    int grounded;
    MState state;
    float downT, blink, flapT, flapCd, cen;
    int balloons[2];
    float dashT, dashCd, dashReload, chainHeat;
    int dashUsed, dashV, dashU, dashDir;
    int plopped;
    float walkT;                 /* tempo andando no chão (anima as pernas) */
    int ba_cl, ba_cd, ba_pl, ba_pd;   /* balões balançam: atual (c) e anterior (p), esquerda/baixo */
    int bc;                      /* cor dos balões (índice da paleta) */
    float sinkT;                 /* intervalo das bolhas enquanto afunda na lava */
    int ring_on;                 /* anel de recarga do dash em andamento */
    float ring_t0;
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

extern Solid g_solids[MAX_SOLIDS];
extern int g_nsolids;
extern Solid g_pits[2];
extern Mouse g_mouse;
extern float g_clock;
extern float g_shake;          /* tempo restante do tremor de tela (batida no chão) */
float game_rndf(void);         /* aleatório [0,1) */

void game_init(unsigned seed);
void game_respawn(void);
void game_step(const Input *in, float dt);
void game_pop_one(void);

/* Converte botões em Input (dash usa a direção segurada, ou a atual se nenhuma). */
Input game_make_input(int left, int right, int up, int down, int flap_edge, int dash_edge);

/* Retângulos do ratinho: corpo + balões. scenery=1 -> caixas de colisão com o cenário (50% menores). */
int game_rects(const Mouse *m, int scenery, Rect out[3]);
/* Deslocamento vertical (px) da animação de onda de um elo de corrente. */
int game_chain_dy(const Solid *c);

/* Animação (para o desenho) */
int game_balx(const Mouse *m, int i);          /* x do balão i em relação ao ratinho */
int game_wing_frame(const Mouse *m);           /* 0 mid, 1 up, 2 down */
int game_ring_frame(const Mouse *m);           /* quadro do anel de recarga (0..2) ou -1 */
int game_legs(const Mouse *m);                 /* 0 ou 1 */
int game_idle_blink(const Mouse *m, int look); /* 1 se está piscando os olhos (parado no chão) */

#endif
