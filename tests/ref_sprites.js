// Executa o código ORIGINAL de web/*.html (blocos de sprite e de balão) e imprime
// no mesmo formato de tests/dump_sprites.c, para comparação byte a byte.
const fs = require('fs');
const path = require('path');
const html = fs.readFileSync(path.join(__dirname, '..', 'web', 'ratmosphere-alpha-0.133.html'), 'utf8');

const pure = html.slice(html.indexOf('/* <PURE>'), html.indexOf('/* </PURE>'));
const palSrc = html.match(/const PAL = \[[^\]]*\];/)[0];
const balSrc = html.slice(html.indexOf('const SHADE ='), html.indexOf('function linePts'));

// canvas falso: guarda só os pixels pintados com fillRect
function mockDocument() {
  return {
    createElement() {
      const cv = { width: 0, height: 0, px: null };
      cv.getContext = function () {
        if (!cv.px) cv.px = Array.from({ length: cv.height }, () => Array(cv.width).fill(null));
        const g = { fillStyle: null, fillRect(x, y, w, h) {
          for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) if (cv.px[y + j] && x + i < cv.width) cv.px[y + j][x + i] = g.fillStyle;
        } };
        return g;
      };
      return cv;
    }
  };
}

const mod = new Function('document', `
  ${palSrc}
  ${pure}
  ${balSrc}
  return { PAL, composeFrame, CH, CW, balloonSprite, balloonDims };
`)(mockDocument());

const names = ['mid', 'up', 'down'];
let out = '';
for (let bare = 0; bare < 2; bare++) for (let eyes = 0; eyes < 3; eyes++)
for (let wing = 0; wing < 3; wing++) for (let legs = 0; legs < 2; legs++) {
  out += `F wing=${wing} legs=${legs} eyes=${eyes} bare=${bare}\n`;
  const g = mod.composeFrame(names[wing], legs, eyes === 2, eyes === 1, !!bare);
  for (const row of g) out += row.join('') + '\n';
}
for (const ci of [8, 12, 14, 10]) {
  out += `B ${ci}\n`;
  const cv = mod.balloonSprite(ci, 1);
  cv.getContext();                       // garante a grade (o sprite já foi pintado antes)
  for (let y = 0; y < 8; y++) {
    let line = '';
    for (let x = 0; x < 7; x++) {
      const c = cv.px[y] && cv.px[y][x];
      line += c ? '0123456789abcdef'[mod.PAL.findIndex(p => p.toLowerCase() === c.toLowerCase())] : '.';
    }
    out += line + '\n';
  }
}
process.stdout.write(out);
