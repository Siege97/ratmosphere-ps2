# Ratmosphere PS2

Port homebrew do jogo Ratmosphere (alpha 0.133) para PlayStation 2, em C com PS2SDK + gsKit.

- `web/` — versão original em HTML/JS (referência da lógica, física e arte)
- `src/game.c` — lógica do jogo (física, colisões, balões, dash), sem dependências de PS2
- `src/sprites.c` — sprites do ratinho e dos balões gerados em código (sem arquivos de imagem)
- `src/scenery.c` — cenário: tijolos, grama, espinhos (textura de fundo), lava, gosma e corrente (animados)
- `src/effects.c` — partículas (poeira, estouro de balão, lava), anel de recarga do dash e detritos do nocaute
- `src/main.c` — vídeo (gsKit), HUD, menus e controle (libpad)
- `src/audio.c`, `src/audio_data.c` — sintetizador de efeitos sonoros (amostras geradas por `tests/gen_audio.js`); o `main.c` envia o áudio ao audsrv
- `src/font.c`, `src/font_atlas.c` — fonte 8x8 do jogo web (gerada por `tests/gen_font.js`)
- `tests/softgs/` + `tests/render_screens.c` — roda o `main.c` de verdade sobre um GS por software e salva capturas (artefato `ratmosphere-screens` no CI)
- `tests/` — testes da lógica, rodam no PC: `./tests/run.sh`
- `assets/` — sprites e sons convertidos

## Build

Com Docker:

    docker run --rm -v "$PWD":/src -w /src ghcr.io/ps2dev/ps2dev:latest make

O GitHub Actions (`.github/workflows/build.yml`) gera o `ratmosphere.elf` a cada push; baixe em Actions > Artifacts.

## Testar

Abra o `.elf` no PCSX2, ou no console real via ULaunchELF (pendrive / Free McBoot).

## Controles (controles nas portas 1 e 2)

| Botão | Ação |
|---|---|
| D-pad | mover / direção do dash (↑ e ↓ fazem dash vertical) |
| X ou Círculo | bater asas |
| Quadrado ou Triângulo | dash |
| Start | iniciar, pausar, continuar ou reiniciar |
| Select | tela inicial: entrar/sair do jogo; pausa e fim: voltar ao menu; jogando: mostrar hitboxes |
| ↑ ↓ ← → | tela inicial: escolhem a linha e mudam jogadores, modo e tempo/vidas |

Com Select, as hitboxes aparecem em contorno: verde = corpo/balões, vermelho = agulha/pés.

## Roadmap

1. [x] Esqueleto: vídeo gsKit, controle, fase desenhada
2. [x] Sprites do ratinho e dos balões (texturas geradas em código)
   - [x] Cenário: fundo, gosma, corrente e lava animadas (idênticos ao jogo web, verificados em teste)
   - [x] Efeitos: partículas, anel de recarga do dash (com flash em silhueta), agulha e asa soltas no nocaute
3. [x] Física e colisões (portadas de `web/`, com testes)
4. [x] Até 4 ratinhos, bots com a IA original, combate, pontuação, modos tempo/vidas, menu/pausa/fim, HUD e texto
5. [x] Áudio: sintetizador em C (blips, ruído e as 4 amostras do jogo web) + audsrv; efeitos nos mesmos pontos do jogo web
6. [ ] Multitap (hoje: portas 1 e 2)
7. [x] 240p (320x240 progressivo, escala 1x, HUD em faixa própria de 16 linhas). Variantes: `ratmosphere-640x240.elf` e `ratmosphere-480i.elf`. Antes: tela cheia 4:3 (campo de 320x224, pixels 2x inteiros; a fase do web fica no centro e ganha chão e uma plataforma de cada lado). HUD e textos dentro da margem de overscan (16 px laterais, 11 px acima e abaixo). Pendente: HUD em faixa própria e ajuste fino de overscan no hardware
