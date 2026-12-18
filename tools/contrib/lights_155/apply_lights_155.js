#!/usr/bin/env node
'use strict';
const fs = require('fs'), path = require('path'), cp = require('child_process');
const HERE = __dirname, TOOLS = path.join(HERE, '..', '..');
const [sim, cfg, ...fxDirs] = process.argv.slice(2);
if (!['2020', '2024'].includes(sim) || !cfg || !fxDirs.length) { console.log('usage: apply_lights_155.js 2024 <systems.cfg> <effects dir>...'); process.exit(2); }
if (sim === '2020') { console.log('MSFS 2020 keeps the RC-40 lights (18/12) - nothing done'); process.exit(5); }
const SKIP_NAMES = new Set(['beacon_top', 'beacon_belly']), SKIP_FX = new Set(['t154_beacon.fx']);

const SRC = fs.readFileSync(path.join(HERE, 'lightdefs_155.cfg'), 'utf8').split(/\r?\n/).filter(l => /^lightdef\.\d+\s*=/.test(l));
const field = (l, k) => { const m = l.match(new RegExp('#' + k + ':([^#]*)')) || l.match(new RegExp('=\\s*' + k + ':([^#]*)')); return m ? m[1].trim() : null; };
const setField = (l, k, v) => l.replace(new RegExp('(#' + k + ':)[^#]*'), '$1' + v);
const want = new Map();
for (let l of SRC) {
  let name = field(l, 'Name');
  if (SKIP_NAMES.has(name)) continue;
  if (/^nav_wingtip_white_[LR]$/.test(name)) l = setField(l, 'PotentiometerIndex', name.endsWith('L') ? '70' : '71');
  const ins = name.match(/^wing_insp_([LR])(\d)$/);
  if (ins) {
    const lat = parseFloat(field(l, 'LocalPosition').split(',')[1]);
    const side = lat < 0 ? 'L' : 'R';
    name = `wing_insp_${side}${ins[2]}`;
    l = l.replace(/Name:wing_insp_[LR]\d/, 'Name:' + name);
    l = setField(l, 'PotentiometerIndex', side === 'L' ? '59' : '60');
  }
  want.set(name, l.replace(/^lightdef\.\d+\s*=\s*/, ''));
}
let text = fs.readFileSync(cfg, 'utf8');
const eol = text.includes('\r\n') ? '\r\n' : '\n';
const seen = new Set();
let changed = 0;
text = text.split(/\r?\n/).map(l => {
  const m = l.match(/^(lightdef\.\d+\s*=\s*)(.*)$/);
  if (!m) return l;
  const name = field(l, 'Name');
  if (!want.has(name)) return l;
  seen.add(name);
  const nl = m[1] + want.get(name);
  if (nl !== l) changed++;
  return nl;
}).join(eol);
const missing = [...want.keys()].filter(n => !seen.has(n));
if (missing.length) { console.log(`${cfg}: lightdefs not found: ${missing.join(', ')}`); process.exit(3); }
fs.writeFileSync(cfg, text);
console.log(`${cfg}: ${changed} of ${want.size} lightdefs updated`);

const os = require('os');
const FX = fs.readdirSync(path.join(HERE, 'effects')).filter(f => /\.fx$/i.test(f) && !SKIP_FX.has(f.toLowerCase()));
let srcDir = path.join(HERE, 'effects');
if (sim === '2020') {
  srcDir = fs.mkdtempSync(path.join(os.tmpdir(), 'fx155_'));
  for (const f of FX) fs.writeFileSync(path.join(srcDir, f), fs.readFileSync(path.join(HERE, 'effects', f), 'utf8').replace(/^Texture=fx_0\.png\r?\n/gim, ''));
  for (const a of [[path.join(TOOLS, 'fx2020.js'), srcDir], [path.join(TOOLS, 'fx_ext_tune.js'), '2020', srcDir]])
    cp.spawnSync('node', a, { stdio: 'ignore' });
  const ov = path.join(srcDir, 'T154_OvhdFlood.fx');
  fs.writeFileSync(ov, fs.readFileSync(ov, 'utf8').replace(/^(Intensity=)([0-9.]+)/m, (m, a, v) => a + Math.min(parseFloat(v), 2.7)));
  const chk = fs.readFileSync(path.join(srcDir, 'T154_EngFlood.fx'), 'utf8');
  if (!chk.includes('; T154_FX2020')) { console.log('2020 scaling did not run'); process.exit(4); }
}
for (const dir of fxDirs) {
  for (const f of FX) fs.copyFileSync(path.join(srcDir, f), path.join(dir, f));
  console.log(`${dir}: ${FX.length} contributed effects (${sim})`);
}
