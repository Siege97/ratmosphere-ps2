// Confere que os dígitos Micro 5 do jogo web (MICRO_ROWS / MICRO_W) são iguais aos de src/hudfont.c.
const fs = require('fs');
const path = require('path');
const html = fs.readFileSync(path.join(__dirname, '..', 'web', 'ratmosphere-alpha-0.134.html'), 'utf8');
const c = fs.readFileSync(path.join(__dirname, '..', 'src', 'hudfont.c'), 'utf8');
const rows = JSON.parse(html.match(/const MICRO_ROWS = (\[\[.*?\]\]);/)[1]);
const w = JSON.parse(html.match(/const MICRO_W = (\[.*?\]);/)[1]);
const cRows = [...c.matchAll(/\{ (0x\d, 0x\d, 0x\d, 0x\d, 0x\d) \}/g)].map(m => m[1].split(', ').map(Number));
const cW = c.match(/HUDFONT_W\[10\] = \{ ([^}]*) \}/)[1].split(',').map(Number);
const same = JSON.stringify(rows) === JSON.stringify(cRows) && JSON.stringify(w) === JSON.stringify(cW);
if (!same) { console.log('FALHOU: fonte do HUD diferente entre web e C'); process.exit(1); }
console.log('fonte do HUD: web e C iguais');
