#include "softgs.h"
typedef struct { int freq, bits, channels; } audsrv_fmt_t;
#define AUDSRV_ERR_NOERROR 0
#define MAX_VOLUME 0x3fff
int audsrv_init(void); int audsrv_set_format(audsrv_fmt_t *); int audsrv_set_volume(int);
int audsrv_available(void); int audsrv_play_audio(const char *, int);
