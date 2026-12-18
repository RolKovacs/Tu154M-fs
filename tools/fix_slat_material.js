'use strict';
const fs = require('fs'), path = require('path');
const dir = process.argv[2], CHECK = process.argv.includes('--check');
if (!dir) { console.error('usage: fix_slat_material.js <model dir> [--check]'); process.exit(2); }
let bad = 0;
for (const f of fs.readdirSync(dir).filter(f => /^x\d_.*_ext\.gltf$/i.test(f)).sort()) {
  const p = path.join(dir, f), g = JSON.parse(fs.readFileSync(p));
  const S = g.materials.findIndex(m => m.name === 'wings_blend_lit_n'), W = g.materials.findIndex(m => m.name === 'wings_lit_n');
  if (S < 0 || W < 0) { console.log(f, 'no slat / wing material'); continue; }
  let n = 0;
  g.meshes.forEach(m => m.primitives.forEach(pr => { if (pr.material === S) { n++; if (!CHECK) pr.material = W; } }));
  if (!n) { console.log(f, 'done'); continue; }
  if (CHECK) { console.log(f, n, 'slat primitive(s) still on wings_blend_lit_n'); bad++; continue; }
  fs.writeFileSync(p, JSON.stringify(g));
  console.log(f, n, 'slat primitive(s) -> wings_lit_n');
}
process.exit(bad ? 1 : 0);
