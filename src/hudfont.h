/* Dígitos 0-9 da fonte Micro 5 (3x5 pixels) para o HUD. Gerado por tests/gen_micro5.py (licença OFL em assets/Micro5-OFL.txt). */
#ifndef HUDFONT_H
#define HUDFONT_H
#define HUDFONT_H_PX 5                                  /* altura dos dígitos */
extern const unsigned char HUDFONT_ROWS[10][5];         /* uma linha por byte, bit 2 = pixel da esquerda */
extern const unsigned char HUDFONT_W[10];               /* largura útil de cada dígito (o '1' tem 2); o espaçamento é 1 pixel */
#endif
