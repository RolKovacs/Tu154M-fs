'use strict';
const fs = require('fs'), path = require('path');
const dir = process.argv[2], CHECK = process.argv.includes('--check');
if (!dir) { console.error('usage: fix_slat_lod.js <model dir> [--check]'); process.exit(2); }
const SLAT_MAT = 'wings_blend_lit_n';
const x0f = fs.readdirSync(dir).find(f => /^x0_.*_ext\.gltf$/i.test(f));
if (!x0f) { console.error('no x0_*_ext.gltf in ' + dir); process.exit(2); }
const load = f => ({ f, g: JSON.parse(fs.readFileSync(path.join(dir, f))), bin: fs.readFileSync(path.join(dir, f.replace(/\.gltf$/i, '.bin'))) });
const A = load(x0f);
const CSZ = { 5120: 1, 5121: 1, 5122: 2, 5123: 2, 5125: 4, 5126: 4 }, NC = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4 };
const base = n => n.replace(/\.\d+$/, '');

function slatPrims(M) {
  const r = {};
  M.g.nodes.forEach(n => {
    if (n.mesh == null) return;
    M.g.meshes[n.mesh].primitives.forEach(p => { if (M.g.materials[p.material] && M.g.materials[p.material].name === SLAT_MAT) r[base(n.name)] = { n, p }; });
  });
  return r;
}
const src = slatPrims(A);
let bad = 0;
for (const f of fs.readdirSync(dir).filter(f => /^x[1-9]_.*_ext\.gltf$/i.test(f)).sort()) {
  const B = load(f);
  if (B.g.asset.extras && B.g.asset.extras.t154_slat_lod) { console.log(f, 'already patched'); continue; }
  const dst = slatPrims(B), names = Object.keys(dst);
  if (!names.length) { console.log(f, 'no slat primitives'); continue; }
  const miss = names.filter(n => !src[n]);
  if (miss.length) { console.error(f, 'no x0 match for', miss.join(' ')); bad++; continue; }
  if (CHECK) { console.log(f, 'NOT patched:', names.length, 'slat primitive(s)'); bad++; continue; }
  const g = B.g;
  const jobs = names.map(nm => {
    const sp = src[nm].p, ag = A.g;
    const pos = ag.accessors[sp.attributes.POSITION], vbv = ag.bufferViews[pos.bufferView];
    const stride = vbv.byteStride;
    const offs = Object.values(sp.attributes).map(i => ag.accessors[i]);
    offs.forEach(a => { if (a.bufferView !== pos.bufferView) throw new Error(nm + ': x0 attributes not interleaved in one bufferView'); });
    const vstart = Math.min(...offs.map(a => a.byteOffset || 0));
    const vbytes = A.bin.subarray((vbv.byteOffset || 0) + vstart, (vbv.byteOffset || 0) + vstart + pos.count * stride);
    const ia = ag.accessors[sp.indices], ibv = ag.bufferViews[ia.bufferView], isz = CSZ[ia.componentType];
    const ibytes = A.bin.subarray((ibv.byteOffset || 0) + (ia.byteOffset || 0), (ibv.byteOffset || 0) + (ia.byteOffset || 0) + ia.count * isz);
    return { nm, sp, stride, vstart, vbytes, ia, ibytes, ibvName: ibv.name };
  });
  const first = dst[names[0]].p;
  const tv = g.accessors[first.attributes.POSITION].bufferView;
  if (g.bufferViews[tv].byteStride !== jobs[0].stride) throw new Error(f + ': vertex stride differs from x0');
  const insert = [];
  const vAdd = [], iAdd = [];
  const tvLen0 = g.bufferViews[tv].byteLength;
  let vcur = tvLen0;
  const ibvFor = {};
  jobs.forEach(j => {
    j.newV = vcur; vAdd.push(j.vbytes); vcur += j.vbytes.length;
  });
  const ivNeed = {};
  jobs.forEach(j => {
    const sz = CSZ[j.ia.componentType];
    if (ibvFor[sz] == null) {
      const cand = g.bufferViews.findIndex(b => b.name === j.ibvName && b.target === 34963);
      if (cand < 0) throw new Error(f + ': no index bufferView named ' + j.ibvName);
      ibvFor[sz] = cand; ivNeed[cand] = { len0: g.bufferViews[cand].byteLength, add: [] };
    }
    const iv = ivNeed[ibvFor[sz]];
    let at = iv.len0 + iv.add.reduce((s, b) => s + b.length, 0);
    const pad = (4 - (at % 4)) % 4; if (pad) { iv.add.push(Buffer.alloc(pad)); at += pad; }
    j.ibv = ibvFor[sz]; j.newI = at; iv.add.push(j.ibytes);
  });
  insert.push({ bv: tv, add: vAdd });
  for (const k of Object.keys(ivNeed)) insert.push({ bv: +k, add: ivNeed[k].add });
  insert.forEach(s => { s.bytes = Buffer.concat(s.add); const p = (4 - (s.bytes.length % 4)) % 4; if (p) s.bytes = Buffer.concat([s.bytes, Buffer.alloc(p)]); });
  const ends = insert.map(s => ({ s, end: (g.bufferViews[s.bv].byteOffset || 0) + g.bufferViews[s.bv].byteLength })).sort((a, b) => a.end - b.end);
  const parts = []; let last = 0;
  const shiftAt = [];
  let delta = 0;
  for (const e of ends) { parts.push(B.bin.subarray(last, e.end), e.s.bytes); last = e.end; delta += e.s.bytes.length; shiftAt.push([e.end, delta]); }
  parts.push(B.bin.subarray(last));
  const nbin = Buffer.concat(parts);
  const shiftOf = off => { let d = 0; for (const [p, dd] of shiftAt) if (off >= p) d = dd; return d; };
  g.bufferViews.forEach((b, i) => {
    const o = b.byteOffset || 0;
    const ins = insert.find(s => s.bv === i);
    b.byteOffset = o + shiftOf(o);
    if (ins) b.byteLength += ins.bytes.length;
  });
  g.buffers[0].byteLength = nbin.length;
  jobs.forEach(j => {
    const ag = A.g, p = dst[j.nm].p, attrs = {};
    for (const [k, ai] of Object.entries(j.sp.attributes)) {
      const a = JSON.parse(JSON.stringify(ag.accessors[ai]));
      a.bufferView = tv; a.byteOffset = j.newV + ((a.byteOffset || 0) - j.vstart);
      a.name = (a.name || '').replace(/^[^_]*_m\d+/, base(dst[j.nm].n.name) + '_x0') || undefined;
      attrs[k] = g.accessors.push(a) - 1;
    }
    const ia = JSON.parse(JSON.stringify(j.ia)); ia.bufferView = j.ibv; ia.byteOffset = j.newI;
    p.attributes = attrs; p.indices = g.accessors.push(ia) - 1;
    if (j.sp.extras) p.extras = JSON.parse(JSON.stringify(j.sp.extras));
  });
  g.asset.extras = Object.assign(g.asset.extras || {}, { t154_slat_lod: 'x0 slat meshes (RC-41)' });
  const vtx = jobs.reduce((s, j) => s + j.vbytes.length / j.stride, 0);
  fs.writeFileSync(path.join(dir, f.replace(/\.gltf$/i, '.bin')), nbin);
  fs.writeFileSync(path.join(dir, f), JSON.stringify(g));
  console.log(f, names.length, 'slat primitive(s) replaced by x0 data (' + vtx + ' vertices), bin', B.bin.length, '->', nbin.length);
}
process.exit(bad ? 1 : 0);
