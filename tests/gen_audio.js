// Gera src/audio_data.c com as 4 amostras do jogo web (5 bits, valores 0-31). Uso: node tests/gen_audio.js > src/audio_data.c
const fs = require('fs'), path = require('path');
const html = fs.readFileSync(path.join(__dirname, '..', 'web', 'ratmosphere-alpha-0.134.html'), 'utf8');
const get = (n) => { const m = html.match(new RegExp('const ' + n + ' = "([A-Za-z0-9+/=]+)"')); if (!m) throw new Error(n); return Buffer.from(m[1], 'base64'); };
const S = [['POP', 'POP_B64', 11025], ['CHAIN', 'CH_B64', 22050], ['SLAP', 'SLAP_B64', 22050], ['ALARM', 'ALARM_B64', 22050]];
let out = '/* GERADO por tests/gen_audio.js a partir das amostras do jogo web (5 bits, valores 0-31). Não edite à mão. */\n#include "audio_data.h"\n\n';
for (const [n, k, rate] of S) {
  const b = get(k);
  for (const v of b) if (v > 31) throw new Error(n + ' valor fora de 0..31: ' + v);
  out += 'const unsigned char SMP_' + n + '[' + b.length + '] = {';
  for (let i = 0; i < b.length; i++) out += (i % 24 === 0 ? '\n    ' : ' ') + b[i] + ',';
  out += '\n};\n\n';
}
process.stdout.write(out);
let h = '/* Amostras de áudio do jogo web (geradas). Valores 0..31; taxa em Hz. */\n#ifndef AUDIO_DATA_H\n#define AUDIO_DATA_H\n\n';
for (const [n, k, rate] of S) { const b = get(k); h += 'extern const unsigned char SMP_' + n + '[' + b.length + '];\n#define SMP_' + n + '_LEN ' + b.length + '\n#define SMP_' + n + '_RATE ' + rate + '\n'; }
h += '\n#endif\n';
fs.writeFileSync(path.join(__dirname, '..', 'src', 'audio_data.h'), h);
