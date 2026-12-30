// Executa o código ORIGINAL do cenário de web/*.html (bloco "Fase") com um canvas falso
// e imprime no mesmo formato de tests/dump_scenery.c, para comparação byte a byte.
const fs = require('fs');
const path = require('path');
const html = fs.readFileSync(path.join(__dirname, '..', 'web', 'ratmosphere-alpha-0.134.html'), 'utf8');

const palSrc = html.match(/const PAL = \[[^\]]*\];/)[0];
const a = html.indexOf('/* ---------- Fase (tiles de 8 px)');
const b = html.indexOf('/* ---------- Física');
if (a < 0 || b < 0) { console.error('marcadores do bloco Fase não encontrados'); process.exit(2); }
let region = html.slice(a, b);

// O jogo web (0.134) já usa o mesmo campo de 320 px e a mesma fase do PS2: as funções de desenho e a lista de sólidos são as ORIGINAIS.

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
  return { PAL, bg, drawLava, drawSlime, drawChain, loadLevel,
           get rubbers() { return rubbers; }, get chains() { return chains; }, get pits() { return pits; },
           get solids() { return solids; }, get spawns() { return SPAWNS; },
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

// ---- fase 2 (e a geometria das duas fases): sólidos na ordem de criação, buracos, pontos de nascimento, fundo, gosma e correntes ----
for (const lv of [0, 1]) {
  mod.loadLevel(lv);
  out += `LEVEL ${lv}\n`;
  mod.solids.forEach(s => { out += `SOLID ${s.t} ${s.x} ${s.y} ${s.w} ${s.h}\n`; });
  out += `LOCKS ${mod.solids.filter(s => s.lock).map(s => s.x + ',' + s.y).join(' ')}\n`;
  mod.pits.forEach(q => { out += `PIT ${q.x} ${q.y} ${q.w} ${q.h}\n`; });
  mod.spawns.forEach(q => { out += `SPAWN ${q.x} ${q.y}\n`; });
  if (lv === 0) continue;                                  // o fundo e os desenhos da fase 1 já foram comparados acima
  out += 'BG\n';
  for (let y = 0; y < 224; y++) {
    let line = '';
    for (let x = 0; x < 320; x++) { const c = mod.bg.px[y][x]; line += c ? idxOf(c) : '?'; }
    out += line + '\n';
  }
  mod.rubbers.forEach((r, n) => {
    r.flash = n % 2 ? 0.12 : 0;
    out += `SLIME2 n=${n}\n`;
    mod.drawSlime(recorder(), r, 0.5);
  });
  mod.chains.forEach((c, n) => {
    if (n % 4 === 0) c.hit = { t0: 3.0 - 0.01 * n, amp: 1.6 + 0.1 * n, dir: n % 8 === 0 ? 1 : -1 };
    out += `CHAIN2 n=${n}\n`;
    mod.drawChain(recorder(), c);
  });
}

process.stdout.write(out);
