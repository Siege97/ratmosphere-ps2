#!/usr/bin/env python3
"""Gera o pacote do jogo web para publicar (Newgrounds, itch.io): um zip com index.html na raiz, só com a janela do jogo.
Uso: python3 tools/make_web_package.py [web/ratmosphere-alpha-X.html] [saida.zip]
Mantém o JavaScript intacto: o painel de ajustes, os comandos e o texto ao redor só ficam escondidos (o código ainda procura esses elementos).
Os controles de toque aparecem só em telas de toque. Sem dependências externas (as fontes do Google não são carregadas)."""
import sys, zipfile, glob, os

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = sys.argv[1] if len(sys.argv) > 1 else sorted(glob.glob(os.path.join(root, 'web', 'ratmosphere-alpha-*.html')))[-1]
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(root, 'dist', 'Ratmosphere-web.zip')
s = open(src, encoding='utf8').read()

def rep(old, new):
    global s
    assert s.count(old) == 1, 'trecho esperado uma vez (achei %d): %s' % (s.count(old), old[:60])
    s = s.replace(old, new)

rep('<link rel="preconnect" href="https://fonts.googleapis.com">\n<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>\n'
    '<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Press+Start+2P&family=VT323&display=swap">\n', '')
rep('<title>Ratmosphere (Copy)</title>', '<title>Ratmosphere</title>')
rep('<header class="top">', '<header class="top" hidden>')
rep('<div class="subrow">', '<div class="subrow" hidden>')
rep('  <div class="btns">\n    <button type="button" class="tgl"', '  <div class="btns" hidden>\n    <button type="button" class="tgl"')
rep('<section class="grid">', '<section class="grid" hidden>')
css = '''/* pacote de publicação: só a janela do jogo, na maior área 4:3 que couber */
[hidden] { display: none !important; }
body { margin: 0; padding: 0; }
.wrap { max-width: none; margin: 0; gap: 0; min-height: 100vh; min-height: 100dvh; justify-content: center; align-items: center; }
.stage { border: 0; border-radius: 0; width: min(100vw, calc(100vh * 4 / 3)); width: min(100vw, calc(100dvh * 4 / 3)); }
@media (pointer: coarse) {
  .wrap { justify-content: flex-start; }
  .stage { width: min(100vw, calc((100vh - 200px) * 4 / 3)); width: min(100vw, calc((100dvh - 200px) * 4 / 3)); }
  .touch { width: 100%; padding: 8px 12px; }
}
@media (pointer: coarse) and (max-width: 440px) {          /* celular em pé: botões menores para não passar da largura */
  .dpad { grid-template-columns: repeat(3, 46px); grid-template-rows: repeat(3, 46px); }
  .dpad button { width: 46px; height: 46px; font-size: 20px; }
  .acts { grid-template-columns: 58px 68px; grid-template-rows: 58px 68px; }
  .touch .dashb { width: 58px; height: 58px; }
  .touch .flap { width: 68px; height: 68px; }
  .touch { gap: 6px; padding: 8px 6px; }
}
@media (pointer: coarse) and (orientation: landscape) {      /* celular deitado: o jogo ocupa a altura toda e os botões ficam nas laterais */
  .wrap { justify-content: center; }
  .stage { width: min(100vw, calc(100vh * 4 / 3)); width: min(100vw, calc(100dvh * 4 / 3)); }
  .touch { position: fixed; left: 0; right: 0; bottom: 0; width: auto; padding: 6px 10px; pointer-events: none; }
  .touch button { pointer-events: auto; opacity: .75; }
  .dpad { grid-template-columns: repeat(3, 46px); grid-template-rows: repeat(3, 46px); }
  .dpad button { width: 46px; height: 46px; font-size: 20px; }
  .acts { grid-template-columns: 58px 68px; grid-template-rows: 58px 68px; }
  .touch .dashb { width: 58px; height: 58px; }
  .touch .flap { width: 68px; height: 68px; }
}
'''
i = s.rindex('</style>')                                     # último bloco de estilo: as regras novas vencem as antigas
s = s[:i] + css + s[i:]
os.makedirs(os.path.dirname(out), exist_ok=True)
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
    z.writestr('index.html', s)
print('gerado', out, '(%d bytes) a partir de %s' % (os.path.getsize(out), os.path.basename(src)))
