#!/usr/bin/env node
'use strict';
const fs = require('fs'), path = require('path');
const DIR = process.argv[2], CHECK = process.argv.includes('--check');
const SMOOTH_DEG = 50, MAT = 'wings_blend_lit_n';
if (!DIR) { console.error('usage: node fix_slat_normals.js <model dir> [--check]'); process.exit(2); }
const CT = {5120: [1, 'Int8', 127], 5121: [1, 'UInt8', 255], 5122: [2, 'Int16LE', 32767], 5123: [2, 'UInt16LE', 65535], 5125: [4, 'UInt32LE', 0], 5126: [4, 'FloatLE', 0]};
const NC = {SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4};
const unit = v => { const l = Math.hypot(v[0], v[1], v[2]) || 1; return [v[0] / l, v[1] / l, v[2] / l]; };
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
for (const f of fs.readdirSync(DIR).filter(f => /_ext\.gltf$/i.test(f))) {
  const p = path.join(DIR, f), g = JSON.parse(fs.readFileSync(p, 'utf8'));
  const mi = g.materials.findIndex(m => m.name === MAT);
  if (mi < 0) { console.log(f, 'no', MAT); continue; }
  if (g.extras && g.extras.t154_slat_normals) { console.log(f, 'already smoothed'); continue; }
  const binPath = path.join(DIR, g.buffers[0].uri), bin = fs.readFileSync(binPath);
  const view = a => { const bv = g.bufferViews[a.bufferView], [sz] = CT[a.componentType], n = NC[a.type];
    return {st: bv.byteStride || sz * n, off: (bv.byteOffset || 0) + (a.byteOffset || 0), sz, n, fn: CT[a.componentType][1], nm: CT[a.componentType][2]}; };
  const read = (ai, norm) => { const a = g.accessors[ai], v = view(a), o = [];
    for (let k = 0; k < a.count; k++) { const e = []; for (let j = 0; j < v.n; j++) { let x = bin['read' + v.fn](v.off + k * v.st + j * v.sz); if (norm && v.nm) x = Math.max(-1, x / v.nm); e.push(x); } o.push(e); }
    return o; };
  const write = (ai, data) => { const a = g.accessors[ai], v = view(a);
    data.forEach((e, k) => e.forEach((x, j) => { let y = x; if (v.nm) y = Math.round(Math.max(-1, Math.min(1, x)) * v.nm); bin['write' + v.fn](y, v.off + k * v.st + j * v.sz); })); };
  const done = new Set(); let prims = 0, verts = 0, before = [], after = [];
  for (const m of g.meshes) for (const pr of m.primitives) {
    if (pr.material !== mi || pr.attributes.NORMAL == null || done.has(pr.attributes.NORMAL)) continue;
    done.add(pr.attributes.NORMAL);
    const P = read(pr.attributes.POSITION, false), N = read(pr.attributes.NORMAL, true), I = read(pr.indices, false).map(x => x[0]);
    const T = pr.attributes.TANGENT != null ? read(pr.attributes.TANGENT, true) : null;
    const faces = [];
    for (let k = 0; k < I.length; k += 3) {
      const [a, b, c] = [P[I[k]], P[I[k + 1]], P[I[k + 2]]];
      const u = [b[0] - a[0], b[1] - a[1], b[2] - a[2]], v = [c[0] - a[0], c[1] - a[1], c[2] - a[2]];
      let fn = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
      const area = Math.hypot(...fn) / 2; if (area < 1e-10) continue;
      fn = unit(fn);
      const ns = unit([0, 1, 2].reduce((s, j) => s.map((x, q) => x + N[I[k + j]][q]), [0, 0, 0]));
      if (dot(fn, ns) < 0) fn = fn.map(x => -x);
      faces.push({fn, area, vs: [I[k], I[k + 1], I[k + 2]]});
    }
    const key = q => q.map(x => Math.round(x * 1000)).join(',');
    const at = new Map();
    faces.forEach(fc => fc.vs.forEach(vi => { const kk = key(P[vi]); if (!at.has(kk)) at.set(kk, []); at.get(kk).push(fc); }));
    const cos = Math.cos(SMOOTH_DEG * Math.PI / 180);
    const out = N.map((n0, vi) => {
      const own = unit(n0), list = at.get(key(P[vi])) || [];
      let s = [0, 0, 0];
      list.forEach(fc => { if (dot(fc.fn, own) >= cos) s = s.map((x, q) => x + fc.fn[q] * fc.area); });
      const nn = Math.hypot(...s) > 0 ? unit(s) : own;
      before.push(Math.acos(Math.max(-1, Math.min(1, dot(own, nn)))) * 180 / Math.PI);
      return n0.length === 4 ? [...nn, n0[3]] : nn;
    });
    if (!CHECK) {
      write(pr.attributes.NORMAL, out);
      if (T) write(pr.attributes.TANGENT, T.map((t, k) => { const n = out[k], d = dot(t, n);
        const tt = unit([t[0] - n[0] * d, t[1] - n[1] * d, t[2] - n[2] * d]); return [...tt, t.length > 3 ? (t[3] < 0 ? -1 : 1) : 1]; }));
    }
    prims++; verts += N.length;
  }
  before.sort((a, b) => a - b);
  const med = before.length ? before[before.length >> 1].toFixed(1) : '-', p90 = before.length ? before[Math.floor(before.length * 0.9)].toFixed(1) : '-';
  if (CHECK) { console.log(f, `${prims} slat primitive(s), ${verts} vertices; normals would move median ${med} deg, p90 ${p90} deg`); continue; }
  fs.writeFileSync(binPath, bin);
  g.extras = Object.assign(g.extras || {}, {t154_slat_normals: {deg: SMOOTH_DEG, prims}});
  fs.writeFileSync(p, JSON.stringify(g));
  console.log(f, `${prims} slat primitive(s), ${verts} vertices smoothed (moved median ${med} deg, p90 ${p90} deg)`);
}
