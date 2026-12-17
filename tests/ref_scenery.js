// Executa o código ORIGINAL do cenário de web/*.html (bloco "Fase") com um canvas falso
// e imprime no mesmo formato de tests/dump_scenery.c, para comparação byte a byte.
const fs = require('fs');
const path = require('path');
const html = fs.readFileSync(path.join(__dirname, '..', 'web', 'ratmosphere-alpha-0.133.html'), 'utf8');

const palSrc = html.match(/const PAL = \[[^\]]*\];/)[0];
const a = html.indexOf('/* ---------- Fase (tiles de 8 px)');
const b = html.indexOf('/* ---------- Física');
if (a < 0 || b < 0) { console.error('marcadores do bloco Fase não encontrados'); process.exit(2); }
let region = html.slice(a, b);

// O port para PS2 usa um campo de 320 px (4:3 com pixels 2x): a fase do web fica deslocada +32 e ganha
// chão nas bordas e uma plataforma de cada lado. As funções de desenho são as ORIGINAIS; só a lista de
// sólidos e os buracos mudam (e precisam ser iguais a src/game.c e src/scenery.c).
const NEWSOL = `const solids = [
    { x: -32, y: -24, w: 384, h: 24, t: 'wall' },
    { x: -32, y: 208, w: 112, h: 16, t: 'brick', art: [0, 208, 80, 16] },
    { x: 104, y: 208, w: 40, h: 16, t: 'brick', art: [104, 208, 40, 16] },
    { x: 176, y: 208, w: 40, h: 16, t: 'brick', art: [176, 208, 40, 16] },
    { x: 240, y: 208, w: 112, h: 16, t: 'brick', art: [240, 208, 80, 16] },
    { x: 70, y: 160, w: 28, h: 8, t: 'brick' },
    { x: 222, y: 160, w: 28, h: 8, t: 'brick' },
    { x: 144, y: 112, w: 32, h: 8, t: 'brick' },
    { x: 58, y: 72, w: 20, h: 8, t: 'brick' },
    { x: 242, y: 72, w: 20, h: 8, t: 'brick' },
    { x: 10, y: 112, w: 26, h: 8, t: 'brick' },
    { x: 284, y: 112, w: 26, h: 8, t: 'brick' },
    ${[0, 8, 16, 24].map(i => `{ x: ${144 + i}, y: 208, w: 8, h: 8, t: 'rubber', flash: 0 }`).join(',\n    ')},
    ${[0, 8, 16, 24].map(i => `{ x: ${144 + i}, y: 216, w: 8, h: 8, t: 'rubber', flash: 0 }`).join(',\n    ')},
    { x: 92, y: 128, w: 8, h: 8, t: 'rubber', flash: 0 },
    { x: 100, y: 128, w: 8, h: 8, t: 'rubber', flash: 0 },
    { x: 212, y: 128, w: 8, h: 8, t: 'rubber', flash: 0 },
    { x: 220, y: 128, w: 8, h: 8, t: 'rubber', flash: 0 },
    { x: 96, y: 20, w: 8, h: 8, t: 'spike' },
    { x: 220, y: 20, w: 8, h: 8, t: 'spike' }
  ];`;
const i0 = region.indexOf('const solids = [');
const i1 = region.indexOf('\n  ];', i0) + 5;
if (i0 < 0 || i1 < 5) { console.error('bloco solids nao encontrado'); process.exit(2); }
region = region.slice(0, i0) + NEWSOL + region.slice(i1);
const pitOld = 'const pits = [{ x: 48, y: 214, w: 24, h: 40 }, { x: 184, y: 214, w: 24, h: 40 }];';
if (!region.includes(pitOld)) { console.error('pits nao encontrados'); process.exit(2); }
region = region.replace(pitOld, 'const pits = [{ x: 80, y: 214, w: 24, h: 40 }, { x: 216, y: 214, w: 24, h: 40 }];');

// canvas falso: guarda os pixels (para o fundo) e pode gravar cada fillRect (para o resto)
let log = null;
function mockDocument() {
  return {
    createElement() {
      const cv = { width: 0, height: 0, px: null };
      cv.getContext = function () {
        if (!cv.px) cv.px = Array.from({ length: cv.height }, () => Array(cv.width).fill(null));
        const g = { fillStyle: null, globalAlpha: 1, fillRect(x, y, w, h) {
          for (let j = 0; j < h; j++) for (let i = 0; i < w; i++)
            if (y + j >= 0 && y + j < cv.height && x + i >= 0 && x + i < cv.width) cv.px[y + j][x + i] = g.fillStyle;
        } };
        return g;
      };
      return cv;
    }
  };
}

const mod = new Function('document', 'W', 'H', `
  ${palSrc}
  var clock = 0;
  ${region}
  return { PAL, bg, drawLava, drawSlime, drawChain, rubbers, chains, pits,
           setClock(v) { clock = v; } };
`)(mockDocument(), 320, 224);

const idxOf = c => '0123456789abcdef'[mod.PAL.findIndex(p => p.toLowerCase() === c.toLowerCase())];
function recorder() {
  // O canvas suaviza um retângulo de 1 px em x fracionário: cobre 2 pixels, cada um com alfa proporcional.
  // (modelamos isso aqui; o port em C faz o mesmo explicitamente)
  return { fillStyle: null, globalAlpha: 1, fillRect(x, y, w, h) {
    const i = mod.PAL.findIndex(p => p.toLowerCase() === String(this.fillStyle).toLowerCase());
    const log = (px, al) => { out += `${i} ${al.toFixed(3)} ${px} ${y} ${w} ${h}\n`; };
    if (Number.isInteger(x)) return log(x, this.globalAlpha);
    if (w !== 1) throw new Error('x fracionário só esperado em retângulos de 1 px');
    const fx = Math.floor(x), fr = x - fx;
    log(fx, this.globalAlpha * (1 - fr));
    log(fx + 1, this.globalAlpha * fr);
  } };
}

let out = 'BG\n';
for (let y = 0; y < 224; y++) {
  let line = '';
  for (let x = 0; x < 320; x++) { const c = mod.bg.px[y][x]; line += c ? idxOf(c) : '?'; }
  out += line + '\n';
}

for (const t of [0, 0.37, 1.1, 2.6, 5.05, 9.9, 33.3]) {
  out += `LAVA ${t.toFixed(2)}\n`;
  mod.drawLava(recorder(), t);
}

for (const t of [0, 0.5, 1.7]) for (const fl of [0, 1]) {
  mod.rubbers.forEach((r, n) => {
    r.flash = fl ? 0.12 : 0;
    out += `SLIME t=${t.toFixed(2)} flash=${fl} n=${n}\n`;
    mod.drawSlime(recorder(), r, t);
  });
}

mod.setClock(3.0);
mod.chains.forEach((c, n) => {
  if (n % 3 === 0) c.hit = { t0: 3.0 - 0.01 * n, amp: (n % 2) ? 1.6 : 2.0 };
  out += `CHAIN n=${n}\n`;
  mod.drawChain(recorder(), c);
});

// tiles da corrente (colunas 0..7 e 8..15 do sprite CHAIN)
const CH = html.match(/const CHAIN = \[([^\]]*)\];/)[1].split(',').map(s => s.trim().slice(1, -1));
out += 'TILES\n';
for (let tile = 0; tile < 2; tile++) for (let y = 0; y < 8; y++) out += CH[y].slice(tile * 8, tile * 8 + 8) + '\n';

process.stdout.write(out);
