// Gera src/font.c a partir dos glifos 8x8 (GLYPHS) do jogo web. Uso: node tests/gen_font.js > src/font.c
const fs = require('fs'), path = require('path');
const html = fs.readFileSync(path.join(__dirname, '..', 'web', 'ratmosphere-alpha-0.133.html'), 'utf8');
const G = JSON.parse(html.match(/const GLYPHS = (\{.*?\});/)[1]);
let out = '/* GERADO por tests/gen_font.js a partir dos glifos do jogo web (Press Start 2P 8x8). Não edite à mão. */\n';
out += '#include "font.h"\n\nconst unsigned char FONT8[96][8] = {\n';
for (let c = 32; c < 128; c++) {
  const hex = G[String.fromCharCode(c)] || '0000000000000000';
  const bytes = []; for (let i = 0; i < 8; i++) bytes.push('0x' + hex.substr(i * 2, 2));
  out += '    { ' + bytes.join(', ') + ' },  /* ' + (c === 92 || c === 42 || c === 47 ? 'cod ' + c : String.fromCharCode(c)) + ' */\n';
}
out += '};\n';
process.stdout.write(out);
