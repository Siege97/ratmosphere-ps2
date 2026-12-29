# Ratmosphere PS2

Port homebrew do jogo Ratmosphere (alpha 0.134) para PlayStation 2, em C com PS2SDK + gsKit.

- `web/` — versão original em HTML/JS (referência da lógica, física e arte)
- `src/game.c` — lógica do jogo (física, colisões, balões, dash), sem dependências de PS2
- `src/sprites.c` — sprites do ratinho e dos balões gerados em código (sem arquivos de imagem)
- `src/scenery.c` — cenário: tijolos, grama, espinhos (textura de fundo), lava, gosma e corrente (animados)
- `src/effects.c` — partículas (poeira, estouro de balão, lava), anel de recarga do dash e detritos do nocaute
- `src/main.c` — vídeo (gsKit), HUD, menus e controle (libpad)
- `src/audio.c`, `src/audio_data.c` — sintetizador de efeitos sonoros (amostras geradas por `tests/gen_audio.js`); o `main.c` envia o áudio ao audsrv
- `src/font.c`, `src/font_atlas.c` — fonte 8x8 do jogo web (gerada por `tests/gen_font.js`)
- `src/hudfont.c` — dígitos 3x5 da fonte [Micro 5](https://fonts.google.com/specimen/Micro+5) (Google Fonts, licença OFL em `assets/Micro5-OFL.txt`) para a pontuação e as vidas no HUD; gerada por `tests/gen_micro5.py`
- `tests/softgs/` + `tests/render_screens.c` — roda o `main.c` de verdade sobre um GS por software e salva capturas (artefato `ratmosphere-screens` no CI)
- `tests/` — testes da lógica, rodam no PC: `./tests/run.sh`
- `assets/` — sprites e sons convertidos

## Build

Com Docker:

    docker run --rm -v "$PWD":/src -w /src ghcr.io/ps2dev/ps2dev:latest make

O GitHub Actions (`.github/workflows/build.yml`) gera o `ratmosphere.elf` a cada push; baixe em Actions > Artifacts.

## Testar

Abra o `.elf` no PCSX2, ou no console real via OPL / ULaunchELF (pendrive / Free McBoot).

Arquivos gerados pelo CI: `ratmosphere.elf` (padrão, 240p), `ratmosphere-480i.elf` (640x448 entrelaçado, na mesma posição),
`ratmosphere-sem-multitap.elf` (fallback se o multitap atrapalhar as portas 1 e 2) e três ELFs de diagnóstico de vídeo
(`ratmosphere-teste-video.elf`, `-teste-cores.elf`, `-teste-uv.elf`; sem som nem multitap).

## Jogo web (alpha 0.134)

`web/ratmosphere-alpha-0.134.html` recebeu os ajustes feitos no PS2, para as duas versões ficarem equivalentes:
campo de 320 px num quadro 4:3 (320x240, faixas pretas de 8 px), a mesma fase (com as duas plataformas novas e os buracos em x = 80 e 216),
HUD sem tarja (relógio como sempre, pontuações em Micro 5 embaixo, corações no modo vidas), popups com seta (`^` pontos em amarelo, `v` vidas
restantes em branco), "vida zero" no modo vidas (contador em 0 ainda joga e pisca em vermelho; morrer elimina) e volume geral +50%.
A 0.133 fica como referência histórica. Os testes de sprites, cenário, efeitos, fonte e áudio comparam o C com o código original da 0.134.

## Ajustes aplicados para o hardware real (leia se algo aparecer deslocado)

Estes ajustes só têm efeito no PS2 real com TV de tubo; o PCSX2 não mostra a diferença. Todos vêm ligados por padrão.

### Ajuste de vídeo para TV de tubo (janela 4:3 quadrada, 2 pixels à esquerda)
- **Problema:** o gsKit monta o 240p com 2880 unidades de vídeo (VCK) de largura, 9 por pixel em 320. É mais largo que o 4:3
  quadrado (2560 VCK, 8 por pixel), e a TV de tubo do autor (Philco, componente) cortava ~20 pixels de jogo de cada lado.
- **O que foi feito** (`src/main.c`, logo depois de `gsKit_init_screen`): `MagH = 7` (8 VCK por pixel), janela de 2560 VCK
  centrada e deslocada **2 pixels de jogo (16 VCK) para a esquerda** (`TV_SHIFT`, ajuste medido na TV). No 480i o gsKit já usa
  2560 VCK; lá só o deslocamento muda, e 240p, 640x240 e 480i terminam com o mesmo início de janela (636 VCK; teste em `tests/render_screens.c`).
- **Efeito colateral:** a imagem fica ~11% mais estreita que com a janela larga, com faixas pretas laterais.
- **Se der problema:** `make NO_TV_ADJUST=1` volta à janela larga do gsKit; `make TV_SHIFT=n` muda o deslocamento (pixels de
  jogo, negativo = direita). Um menu de opções para escolher modo de vídeo está planejado.

### Correção de UV das texturas (meio pixel)
- **Problema:** no PS2 real, um sprite texturizado com UV inteiro lia o texel errado (1 texel deslocado para cima e para a
  esquerda): bordas de 1 pixel em texturas perdiam dois lados, a lava (retângulos) parecia deslocada dos tijolos (textura) e
  os balões ganhavam uma ponta. O PCSX2 não reproduz (descoberto com `ratmosphere-teste-uv.elf`).
- **O que foi feito:** `tsprite()` soma `uv_bias` (0,5) pixel de tela às coordenadas U/V; os detritos giratórios (quad) somam 0,5 texel.
- **Se der problema:** `uv_bias` em `src/main.c` (0 desliga). A causa exata no GS não foi determinada; o valor foi achado por teste em hardware.

### Volume
- O mixer aplica `AUDIO_MASTER` (1,5; `src/audio.h`) sobre o nível original do jogo web, com limitação em ±32767.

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
6. [x] Multitap (até 4 jogadores: portas 1 e 2 e os slots do multitap; `ratmosphere-sem-multitap.elf` é o fallback) (implementado; ainda não confirmado pelo autor com 3 e 4 controles)
7. [x] 240p (320x240 progressivo, escala 1x): campo de 224 linhas centrado na janela visivel (~224 linhas em NTSC), HUD sobre o teto. Variantes: `ratmosphere-480i.elf` (código para 640x240 progressivo: `make VIDEO=VIDEO_640X240`). Ajuste de TV: ver acima.

## Pacote para publicar o jogo web

`python3 tools/make_web_package.py` gera `dist/Ratmosphere-web.zip` (index.html na raiz, só a janela do jogo em 4:3, sem fontes externas, controles de toque só em telas de toque), pronto para Newgrounds e itch.io.

## Fases

O menu inicial tem uma linha "FASE 1 / FASE 2". Os dados de cada fase existem em tres lugares que precisam ficar iguais: `levelData()` no jogo web, `build_level()` em `src/game.c` e as tabelas de `src/scenery.c` (fundo). `tests/ref_scenery.js` compara os tres (solidos, buracos, pontos de nascimento, fundo, gosma e correntes das duas fases). Na fase 2 os espinhos do chao sao desenhados com as pontas para cima; na logica continuam sendo blocos solidos que estouram baloes encostados neles.
