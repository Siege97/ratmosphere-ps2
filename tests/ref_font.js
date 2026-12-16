// Referência: glifos e larguras do jogo web (GLYPHS, textW).
const fs = require('fs'), path = require('path');
const html = fs.readFileSync(path.join(__dirname, '..', 'web', 'ratmosphere-alpha-0.133.html'), 'utf8');
const G = JSON.parse(html.match(/const GLYPHS = (\{.*?\});/)[1]);
const textW = (s, px) => s.length * (px + 1) - 1;
let out = '';
for (let c = 33; c < 127; c++) {
  const hex = G[String.fromCharCode(c)];
  if (!hex) { out += 'G ' + c + ' nenhum\n'; continue; }
  out += 'G ' + c; for (let i = 0; i < 8; i++) out += ' ' + hex.substr(i * 2, 2); out += '\n';
}
out += 'W ' + [textW('RATMOSPHERE', 16), textW('0', 8), textW('APERTE START PARA INICIAR', 8)].join(' ') + '\n';
process.stdout.write(out);
