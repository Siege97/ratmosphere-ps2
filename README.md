# Ratmosphere PS2

Port homebrew do jogo Ratmosphere (alpha 0.133) para PlayStation 2, em C com PS2SDK + gsKit.

- `web/` — versão original em HTML/JS (referência da lógica, física e arte)
- `src/game.c` — lógica do jogo (física, colisões, balões, dash), sem dependências de PS2
- `src/main.c` — vídeo (gsKit) e controle (libpad)
- `tests/` — testes da lógica, rodam no PC: `./tests/run.sh`
- `assets/` — sprites e sons convertidos

## Build

Com Docker:

    docker run --rm -v "$PWD":/src -w /src ghcr.io/ps2dev/ps2dev:latest make

O GitHub Actions (`.github/workflows/build.yml`) gera o `ratmosphere.elf` a cada push; baixe em Actions > Artifacts.

## Testar

Abra o `.elf` no PCSX2, ou no console real via ULaunchELF (pendrive / Free McBoot).

## Controles (sandbox de física)

| Botão | Ação |
|---|---|
| D-pad | mover / direção do dash (↑ e ↓ fazem dash vertical) |
| X | bater asas |
| Quadrado | dash |
| Círculo | estourar um balão |
| Triângulo | renascer |
| Start | pausa |

Os retângulos são a hitbox real: balão vermelho = ataque, roxo escuro = colisão com o cenário, branco = agulha/pés.

## Roadmap

1. [x] Esqueleto: vídeo gsKit, controle, fase desenhada
2. [ ] Sprites como texturas (ratinho, balões, fundo)
3. [x] Física e colisões (portadas de `web/`, 1 ratinho, com testes)
4. [ ] Bots, pontuação, modos tempo/vidas
5. [ ] Áudio (audsrv) e HUD/menus
6. [ ] Multitap, até 4 jogadores
