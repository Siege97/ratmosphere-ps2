// Executa o código ORIGINAL de efeitos de web/*.html (anel de recarga, partículas, detritos)
// e imprime no mesmo formato de tests/dump_effects.c, para comparação byte a byte.
const fs = require('fs');
const path = require('path');
const html = fs.readFileSync(path.join(__dirname, '..', 'web', 'ratmosphere-alpha-0.134.html'), 'utf8');

const cut = (from, to) => {
  const a = html.indexOf(from), b = html.indexOf(to, a);
  if (a < 0 || b < 0) { console.error('trecho não encontrado: ' + from); process.exit(2); }
  return html.slice(a, b);
};
const palSrc = html.match(/const PAL = \[[^\]]*\];/)[0];
const looksSrc = html.match(/const LOOKS = \[[\s\S]*?\n  \];/)[0];
const linePtsSrc = cut('function linePts', '/* ---------- Fase');
const ringsSrc = cut('const rings = [];', 'const tintCache');
const drawDebrisSrc = cut('function drawDebris()', 'function draw() {');
const fxStart = html.indexOf('ctx.globalAlpha = Math.min(1, q.life / q.max * 1.5);');
const fxEnd = html.indexOf('\n', html.indexOf('ctx.fillRect(Math.round(q.x)', fxStart));
const fxSnippet = html.slice(fxStart, fxEnd);

let out = '';
const idx = c => PALARR.findIndex(p => p.toLowerCase() === String(c).toLowerCase());
let PALARR;
const z = v => (Math.abs(v) < 0.0005 ? 0 : v);

function recorder() {
  return { fillStyle: null, globalAlpha: 1, fillRect(x, y, w, h) {
    out += `${idx(this.fillStyle)} ${this.globalAlpha.toFixed(3)} ${x} ${y} ${w} ${h}\n`;
  } };
}

// ---- anel de recarga ----
const ringMod = new Function('linePtsCtx', `
  ${palSrc}
  ${looksSrc}
  ${linePtsSrc}
  var clock = 0, ctx = null;
  function blip() {}
  ${ringsSrc}
  return { PAL, rings, drawRings, setCtx(c) { ctx = c; }, setClock(v) { clock = v; } };
`)();
PALARR = ringMod.PAL;
for (let k = 0; k < 3; k++) {
  out += `RING k=${k}\n`;
  const m = { x: 96, y: 46, state: 'alive', look: 0 };
  ringMod.rings.length = 0;
  ringMod.rings.push({ m, t0: 1 });
  ringMod.setClock(1 + k * 0.05 + 0.01);
  ringMod.setCtx(recorder());
  ringMod.drawRings();
}

// ---- partículas ----
out += 'FX\n';
const fxList = [
  { x: 12.25, y: 40.5, life: 0.25, max: 0.25, c: 7, sz: 1 },
  { x: 80.75, y: 100.25, life: 0.125, max: 0.5, c: 8, sz: 1 },
  { x: 200.5, y: 20.75, life: 0.25, max: 0.5, c: 10, sz: 2 },
  { x: 33.0, y: 66.0, life: 0.0625, max: 0.25, c: 9, sz: 1 },
  { x: 150.5, y: 150.5, life: 0.5, max: 0.5, c: 3, sz: 2 },
];
{
  const ctx = recorder();
  const run = new Function('ctx', 'fx', 'PAL', `for (let i = 0; i < fx.length; i++) { const q = fx[i]; ${fxSnippet} }`);
  run(ctx, fxList, PALARR);
}

// ---- detritos (com um canvas falso que acompanha a matriz de transformação) ----
out += 'DEBRIS\n';
class Ctx2D {
  constructor() { this.m = [1, 0, 0, 1, 0, 0]; this.stack = []; this.globalAlpha = 1; this.lines = []; }
  save() { this.stack.push([this.m.slice(), this.globalAlpha]); }
  restore() { [this.m, this.globalAlpha] = this.stack.pop(); }
  mul(B) {
    const A = this.m;
    this.m = [A[0] * B[0] + A[2] * B[1], A[1] * B[0] + A[3] * B[1], A[0] * B[2] + A[2] * B[3], A[1] * B[2] + A[3] * B[3],
              A[0] * B[4] + A[2] * B[5] + A[4], A[1] * B[4] + A[3] * B[5] + A[5]];
  }
  translate(x, y) { this.mul([1, 0, 0, 1, x, y]); }
  rotate(a) { this.mul([Math.cos(a), Math.sin(a), -Math.sin(a), Math.cos(a), 0, 0]); }
  scale(x, y) { this.mul([x, 0, 0, y, 0, 0]); }
  drawImage(cv, dx, dy) {
    const P = (x, y) => [this.m[0] * x + this.m[2] * y + this.m[4], this.m[1] * x + this.m[3] * y + this.m[5]];
    const c = [P(dx, dy), P(dx + cv.width, dy), P(dx + cv.width, dy + cv.height), P(dx, dy + cv.height)].flat();
    this.lines.push(`${this._kind} ${this.globalAlpha.toFixed(3)} ` + c.map(v => z(v).toFixed(3)).join(' '));
  }
}
const debris = [
  { k: 'needle', f: 1, look: 0, x: 100.25, y: 50.5, rot: 0.5, life: 0.25 },
  { k: 'wing', f: -1, look: 0, x: 100.25, y: 50.5, rot: 0.5, life: 0.125 },
  { k: 'needle', f: -1, look: 0, x: 20.0, y: 30.0, rot: -1.25, life: 2.0 },
  { k: 'wing', f: 1, look: 0, x: 200.75, y: 90.25, rot: 3.0, life: 0.375 },
  { k: 'needle', f: 1, look: 0, x: 128.0, y: 112.0, rot: 0.0, life: 1.0 },
];
{
  const ctx = new Ctx2D();
  new Function('ctx', 'debris', `
    const LOOKS = [{}];
    function debrisSprite(kind) { ctx._kind = kind === 'needle' ? 0 : 1; return { width: kind === 'needle' ? 5 : 3, height: 3 }; }
    ${drawDebrisSrc}
    drawDebris();
  `)(ctx, debris);
  out += ctx.lines.join('\n') + '\n';
}

process.stdout.write(out);
