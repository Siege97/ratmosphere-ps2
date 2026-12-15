#!/bin/sh
# Compila e roda os testes da lógica no PC (gcc/clang comum, sem PS2SDK).
set -e
cd "$(dirname "$0")/.."
${CC:-gcc} -std=c99 -Wall -Wextra -O2 -o /tmp/ratmo_sim_test tests/sim_test.c src/game.c -lm
/tmp/ratmo_sim_test
