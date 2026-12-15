# Ratmosphere PS2

Port homebrew do jogo Ratmosphere (alpha 0.133) para PlayStation 2, em C com PS2SDK + gsKit.

- `web/` — versão original em HTML/JS (referência da lógica, física e arte)
- `src/` — código C do port
- `assets/` — sprites e sons convertidos

## Build

Com Docker:

    docker run --rm -v "$PWD":/src -w /src ghcr.io/ps2dev/ps2dev:latest make

O GitHub Actions (`.github/workflows/build.yml`) gera o `ratmosphere.elf` a cada push; baixe em Actions > Artifacts.

## Testar

Abra o `.elf` no PCSX2, ou no console real via ULaunchELF (pendrive / Free McBoot).

## Roadmap

1. [x] Esqueleto: vídeo gsKit, controle, fase desenhada
2. [ ] Sprites como texturas (ratinho, balões, fundo)
3. [ ] Física e colisões (portar de `web/`)
4. [ ] Bots, pontuação, modos tempo/vidas
5. [ ] Áudio (audsrv) e HUD/menus
6. [ ] Multitap, até 4 jogadores
