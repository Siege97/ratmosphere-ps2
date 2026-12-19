// Executa o código ORIGINAL de web/*.html (blocos de sprite e de balão) e imprime
// no mesmo formato de tests/dump_sprites.c, para comparação byte a byte.
const fs = require('fs');
const path = require('path');
const html = fs.readFileSync(path.join(__dirname, '..', 'web', 'ratmosphere-alpha-0.134.html'), 'utf8');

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

const looksSrc = html.match(/const LOOKS = \[[\s\S]*?\n  \];/)[0];
const debrisSrc = html.slice(html.indexOf('function debrisSprite'), html.indexOf('function drawDebris'));
const mod = new Function('document', `
  ${palSrc}
  ${pure}
  ${balSrc}
  ${looksSrc}
  const debrisCache = {};
  ${debrisSrc}
  return { PAL, composeFrame, CH, CW, balloonSprite, balloonDims, debrisSprite };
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
for (let look = 0; look < 4; look++) for (const kind of ['needle', 'wing']) {
  out += `D ${kind} ${look}\n`;
  const cv = mod.debrisSprite(kind, look);
  cv.getContext();
  for (let y = 0; y < 3; y++) {
    let line = '';
    for (let x = 0; x < cv.width; x++) {
      const c = cv.px[y] && cv.px[y][x];
      line += c ? '0123456789abcdef'[mod.PAL.findIndex(p => p.toLowerCase() === c.toLowerCase())] : '.';
    }
    out += line + '\n';
  }
}
for (let bare = 0; bare < 2; bare++) for (let eyes = 0; eyes < 3; eyes++)
for (let wing = 0; wing < 3; wing++) for (let legs = 0; legs < 2; legs++) {
  out += `S wing=${wing} legs=${legs} eyes=${eyes} bare=${bare}\n`;
  const g = mod.composeFrame(names[wing], legs, eyes === 2, eyes === 1, !!bare);
  for (const row of g) out += row.map(c => (c === '.' ? '.' : '#')).join('') + '\n';   // tinted(): todo pixel opaco vira a cor do corpo
}
process.stdout.write(out);
