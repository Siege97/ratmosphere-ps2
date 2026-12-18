/* Renderiza a tela de teste de vídeo (main.c compilado com -DDIAG) e salva a captura. Uso: render_diag <pasta> */
#include <stdio.h>
#include <stdlib.h>
#include "softgs/softgs.h"
extern int game_main(void);
static const char *outdir = ".";
static void on_frame(int f)
{
    if (f < 6) return;
    char path[512];
    snprintf(path, sizeof path, "%s/diag.png", outdir);
    softgs_dump_png(path);
    printf("teste de video: captura ok\n");
    exit(0);
}
int main(int argc, char **argv)
{
    if (argc > 1) outdir = argv[1];
    softgs_on_frame = on_frame;
    return game_main();
}
