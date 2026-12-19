#!/bin/sh
# Compila e roda os testes no PC (gcc/clang comum, sem PS2SDK):
#  1) lógica do jogo (física, colisões, bots, combate, pontuação, modos, menu)  2) sprites idênticos ao código original do jogo web (precisa de node)
set -e
cd "$(dirname "$0")/.."
CC="${CC:-gcc}"

$CC -std=c99 -Wall -Wextra -O2 -o /tmp/ratmo_sim_test tests/sim_test.c src/game.c src/effects.c -lm
/tmp/ratmo_sim_test

$CC -std=c99 -Wall -Wextra -O2 -o /tmp/ratmo_match_test tests/match_test.c src/game.c src/effects.c -lm
/tmp/ratmo_match_test

# sintetizador de som: amplitude, duração, frequência, atrasos, amostras idênticas às do jogo web
$CC -std=c99 -Wall -Wextra -O2 -o /tmp/ratmo_audio_test tests/audio_test.c src/audio.c src/audio_data.c -lm
/tmp/ratmo_audio_test

$CC -std=c99 -Wall -Wextra -O2 -o /tmp/ratmo_dump_sprites tests/dump_sprites.c src/sprites.c -lm
if command -v node >/dev/null 2>&1; then
  /tmp/ratmo_dump_sprites > /tmp/ratmo_sprites_c.txt
  node tests/ref_sprites.js > /tmp/ratmo_sprites_js.txt
  if diff -q /tmp/ratmo_sprites_c.txt /tmp/ratmo_sprites_js.txt >/dev/null; then
    echo "sprites: identicos ao jogo web ($(grep -c '^F ' /tmp/ratmo_sprites_c.txt) quadros + $(grep -c '^B ' /tmp/ratmo_sprites_c.txt) baloes)"
  else
    echo "FALHOU: sprites diferem do jogo web"; diff /tmp/ratmo_sprites_c.txt /tmp/ratmo_sprites_js.txt | head -20; exit 1
  fi
else
  echo "(node nao encontrado: comparacao de sprites ignorada)"
fi

$CC -std=c99 -Wall -Wextra -O2 -o /tmp/ratmo_dump_scenery tests/dump_scenery.c src/scenery.c src/sprites.c src/game.c src/effects.c -lm
if command -v node >/dev/null 2>&1; then
  /tmp/ratmo_dump_scenery > /tmp/ratmo_scenery_c.txt
  node tests/ref_scenery.js > /tmp/ratmo_scenery_js.txt
  if diff -q /tmp/ratmo_scenery_c.txt /tmp/ratmo_scenery_js.txt >/dev/null; then
    echo "cenario: identico ao jogo web (fundo, lava, gosma, corrente)"
  else
    echo "FALHOU: cenario difere do jogo web"; diff /tmp/ratmo_scenery_c.txt /tmp/ratmo_scenery_js.txt | head -20; exit 1
  fi
fi

$CC -std=c99 -Wall -Wextra -O2 -o /tmp/ratmo_bg_order tests/bg_order_test.c src/scenery.c src/sprites.c src/game.c src/effects.c -lm
/tmp/ratmo_bg_order

$CC -std=c99 -Wall -Wextra -O2 -o /tmp/ratmo_dump_effects tests/dump_effects.c src/effects.c src/game.c src/scenery.c src/sprites.c -lm
if command -v node >/dev/null 2>&1; then
  /tmp/ratmo_dump_effects > /tmp/ratmo_fx_c.txt
  node tests/ref_effects.js > /tmp/ratmo_fx_js.txt
  if diff -q /tmp/ratmo_fx_c.txt /tmp/ratmo_fx_js.txt >/dev/null; then
    echo "efeitos: identicos ao jogo web (anel de recarga, particulas, detritos)"
  else
    echo "FALHOU: efeitos diferem do jogo web"; diff /tmp/ratmo_fx_c.txt /tmp/ratmo_fx_js.txt | head -20; exit 1
  fi
fi

# fonte: glifos idênticos aos do jogo web
$CC -std=c99 -Wall -Wextra -O2 -o /tmp/ratmo_dump_font tests/dump_font.c src/font.c src/font_atlas.c
if command -v node >/dev/null 2>&1; then
  /tmp/ratmo_dump_font > /tmp/ratmo_font_c.txt
  node tests/ref_font.js > /tmp/ratmo_font_js.txt
  if diff -q /tmp/ratmo_font_c.txt /tmp/ratmo_font_js.txt >/dev/null; then
    echo "fonte: identica ao jogo web ($(grep -c '^G ' /tmp/ratmo_font_c.txt) glifos)"
  else
    echo "FALHOU: fonte difere do jogo web"; diff /tmp/ratmo_font_c.txt /tmp/ratmo_font_js.txt | head -20; exit 1
  fi
fi

# dígitos Micro 5 do HUD: iguais no jogo web e no C
if command -v node >/dev/null 2>&1; then
  node tests/check_hudfont.js || exit 1
fi

# main.c de verdade (renomeado para game_main) sobre um GS por software: compila o desenho/controle e salva capturas de tela
SHOTS="${SHOTS_DIR:-/tmp/ratmo_shots}"
mkdir -p "$SHOTS"
SRCS="src/game.c src/sprites.c src/scenery.c src/effects.c src/font.c src/font_atlas.c src/hudfont.c src/audio.c src/audio_data.c"
# padrão: 240p (320x240) com faixa de HUD; as outras variantes de vídeo ficam em subpastas
for V in "" "-DVIDEO_640X240" "-DVIDEO_480I" "-DNO_TV_ADJUST"; do
  case "$V" in "") D="$SHOTS";; "-DVIDEO_640X240") D="$SHOTS/640x240";; "-DNO_TV_ADJUST") D="$SHOTS/sem_ajuste_tv";; *) D="$SHOTS/480i";; esac
  mkdir -p "$D"
  $CC -std=gnu99 -Wall -Wextra -O2 -Itests/softgs $V -Dmain=game_main -c src/main.c -o /tmp/ratmo_main_soft.o
  $CC -std=gnu99 -Wall -Wextra -O2 -Itests/softgs $V -o /tmp/ratmo_render tests/render_screens.c tests/softgs/softgs.c /tmp/ratmo_main_soft.o $SRCS -lm
  /tmp/ratmo_render "$D" 0
  if [ -z "$V" ]; then /tmp/ratmo_render "$D" 1; /tmp/ratmo_render "$D" 2; /tmp/ratmo_render "$D" 3; /tmp/ratmo_render "$D" 4; fi
done
# tela de teste de vídeo (DIAG)
$CC -std=gnu99 -Wall -Wextra -O2 -Itests/softgs -DDIAG -Dmain=game_main -c src/main.c -o /tmp/ratmo_main_diag.o
$CC -std=gnu99 -Wall -Wextra -O2 -Itests/softgs -o /tmp/ratmo_render_diag tests/render_diag.c tests/softgs/softgs.c /tmp/ratmo_main_diag.o $SRCS -lm
mkdir -p "$SHOTS/diag" && /tmp/ratmo_render_diag "$SHOTS/diag"
# teste de cores (DIAG_CORES)
$CC -std=gnu99 -Wall -Wextra -O2 -Itests/softgs -DDIAG_CORES -Dmain=game_main -c src/main.c -o /tmp/ratmo_main_cores.o
$CC -std=gnu99 -Wall -Wextra -O2 -Itests/softgs -o /tmp/ratmo_render_cores tests/render_diag.c tests/softgs/softgs.c /tmp/ratmo_main_cores.o $SRCS -lm
mkdir -p "$SHOTS/cores" && /tmp/ratmo_render_cores "$SHOTS/cores"
# teste de UV (DIAG_UV)
$CC -std=gnu99 -Wall -Wextra -O2 -Itests/softgs -DDIAG_UV -Dmain=game_main -c src/main.c -o /tmp/ratmo_main_uv.o
$CC -std=gnu99 -Wall -Wextra -O2 -Itests/softgs -o /tmp/ratmo_render_uv tests/render_diag.c tests/softgs/softgs.c /tmp/ratmo_main_uv.o $SRCS -lm
mkdir -p "$SHOTS/uv" && /tmp/ratmo_render_uv "$SHOTS/uv"
$CC -std=c99 -Wall -Wextra -O2 -o /tmp/ratmo_render_sfx tests/render_sfx.c src/audio.c src/audio_data.c -lm
/tmp/ratmo_render_sfx "$SHOTS/sfx_preview.wav" > "$SHOTS/sfx_preview.txt"
echo "capturas de tela e audio em $SHOTS"
