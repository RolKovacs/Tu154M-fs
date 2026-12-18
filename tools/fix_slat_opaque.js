#!/usr/bin/env node
'use strict';
const fs = require('fs'), path = require('path');
const DIR = process.argv[2], CHECK = process.argv.includes('--check');
if (!DIR) { console.error('usage: node fix_slat_opaque.js <model dir> [--check]'); process.exit(2); }
let bad = 0;
for (const f of fs.readdirSync(DIR).filter(f => /_ext\.gltf$/i.test(f))) {
  const p = path.join(DIR, f), txt = fs.readFileSync(p, 'utf8'), g = JSON.parse(txt);
  const mats = g.materials.filter(m => m.name === 'wings_blend_lit_n');
  const blend = mats.filter(m => m.alphaMode === 'BLEND');
  if (CHECK) { console.log(f, mats.length ? `${blend.length} of ${mats.length} still BLEND` : 'no wings_blend_lit_n'); bad += blend.length; continue; }
  if (!blend.length) { console.log(f, mats.length ? 'already opaque' : 'no wings_blend_lit_n'); continue; }
  blend.forEach(m => { delete m.alphaMode; delete m.alphaCutoff; });
  fs.writeFileSync(p, JSON.stringify(g));
  console.log(f, `${blend.length} material(s) -> OPAQUE`);
}
if (CHECK && bad) process.exit(1);
