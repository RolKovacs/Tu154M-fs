#!/usr/bin/env node
'use strict';
const fs = require('fs'), path = require('path');
const ROOT = path.join(__dirname, '..');
const args = process.argv.slice(2), DRY = args.includes('--dry');
const DIRS = args.filter(a => !a.startsWith('--'));
if (!DIRS.length) DIRS.push(path.join(ROOT, 'project/PackageSources/SimObjects/Airplanes/TU154M_2024/common/model'),
  path.join(ROOT, 'project2020/PackageSources/SimObjects/Airplanes/TU154M_2024/model'));
const GAP = 0.004;
const PAIRS = [
  ['tu154_cockpit_m445_clk', 'sard_scales_m006', 0.003],
  ['tu154_cockpit_m1044', 'sard_scales_m008', 0.002],
];

for (const DIR of DIRS) {
  const gf = fs.readdirSync(DIR).find(f => /^x0_.*_interior\.gltf$/.test(f));
  const GLTF = path.join(DIR, gf), BIN = path.join(DIR, gf.replace(/\.gltf$/, '.bin'));
  const g = JSON.parse(fs.readFileSync(GLTF, 'utf8'));
  let bin = fs.readFileSync(BIN);
  const parent = new Map();
  g.nodes.forEach((n, i) => (n.children || []).forEach(c => parent.set(c, i)));
  const byName = new Map(g.nodes.map((n, i) => [n.name, i]));
  const mul = (a, b) => { const r = new Array(16).fill(0); for (let i = 0; i < 4; i++) for (let j = 0; j < 4; j++) for (let k = 0; k < 4; k++) r[j * 4 + i] += a[k * 4 + i] * b[j * 4 + k]; return r; };
  function local(n) {
    if (n.matrix) return n.matrix;
    const t = n.translation || [0, 0, 0], q = n.rotation || [0, 0, 0, 1], s = n.scale || [1, 1, 1], [x, y, z, w] = q;
    const R = [1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w), 0, 2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w), 0, 2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y), 0, 0, 0, 0, 1];
    for (let c = 0; c < 3; c++) for (let r = 0; r < 3; r++) R[c * 4 + r] *= s[c];
    R[12] = t[0]; R[13] = t[1]; R[14] = t[2]; return R;
  }
  function world(i) { const ch = []; for (let k = i; k != null; k = parent.get(k)) ch.unshift(k); let M = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]; for (const k of ch) M = mul(M, local(g.nodes[k])); return M; }
  const xf = (M, p) => [0, 1, 2].map(c => M[c] * p[0] + M[4 + c] * p[1] + M[8 + c] * p[2] + M[12 + c]);
  function inv(M) {
    const a = M[0], b = M[4], c = M[8], d = M[1], e = M[5], f = M[9], h = M[2], i = M[6], j = M[10];
    const det = a * (e * j - f * i) - b * (d * j - f * h) + c * (d * i - e * h);
    const R = [(e * j - f * i) / det, -(d * j - f * h) / det, (d * i - e * h) / det, 0,
      -(b * j - c * i) / det, (a * j - c * h) / det, -(a * i - b * h) / det, 0,
      (b * f - c * e) / det, -(a * f - c * d) / det, (a * e - b * d) / det, 0, 0, 0, 0, 1];
    const t = xf(R, [M[12], M[13], M[14]]);
    R[12] = -t[0]; R[13] = -t[1]; R[14] = -t[2]; return R;
  }
  const posInfo = ai => { const a = g.accessors[ai], v = g.bufferViews[a.bufferView]; return { a, off: (v.byteOffset || 0) + (a.byteOffset || 0), st: v.byteStride || 12 }; };
  function readPos(ai) { const { a, off, st } = posInfo(ai); const o = []; for (let k = 0; k < a.count; k++) o.push([0, 1, 2].map(c => bin.readFloatLE(off + k * st + c * 4))); return o; }
  function readIdx(ai) {
    const a = g.accessors[ai], v = g.bufferViews[a.bufferView], o = (v.byteOffset || 0) + (a.byteOffset || 0), out = [];
    for (let k = 0; k < a.count; k++) out.push(a.componentType === 5125 ? bin.readUInt32LE(o + k * 4) : a.componentType === 5123 ? bin.readUInt16LE(o + k * 2) : bin[o + k]);
    return out;
  }
  function bounds(ni) {
    const M = world(ni), mn = [1e9, 1e9, 1e9], mx = [-1e9, -1e9, -1e9];
    for (const p of g.meshes[g.nodes[ni].mesh].primitives) for (const v of readPos(p.attributes.POSITION)) {
      const w = xf(M, v); for (let c = 0; c < 3; c++) { mn[c] = Math.min(mn[c], w[c]); mx[c] = Math.max(mx[c], w[c]); }
    }
    return { mn, mx };
  }
  let changed = 0;
  for (const [clk, vis, margin] of PAIRS) {
    const ci = byName.get(clk), vi = byName.get(vis);
    if (ci == null || vi == null) { console.error(`${DIR}: ${ci == null ? clk : vis} missing`); process.exitCode = 1; continue; }
    const T = bounds(vi), C = bounds(ci), M = world(ci), Mi = inv(M);
    const lo = [T.mx[0] + GAP, T.mn[1] - margin, T.mn[2] - margin], hi = [T.mx[0] + GAP, T.mx[1] + margin, T.mx[2] + margin];
    const map = (w) => [lo[0], lo[1] + (w[1] - C.mn[1]) / (C.mx[1] - C.mn[1]) * (hi[1] - lo[1]), lo[2] + (w[2] - C.mn[2]) / (C.mx[2] - C.mn[2]) * (hi[2] - lo[2])];
    for (const prim of g.meshes[g.nodes[ci].mesh].primitives) {
      const users = g.meshes.filter(m => m.primitives.some(p => p.attributes.POSITION === prim.attributes.POSITION)).length;
      if (users > 1 || g.nodes.filter(n => n.mesh === g.nodes[ci].mesh).length > 1) { console.error(`${clk}: shared mesh / positions, not touched`); process.exitCode = 1; continue; }
      const { a, off, st } = posInfo(prim.attributes.POSITION);
      const P = readPos(prim.attributes.POSITION), N = P.map(p => xf(Mi, map(xf(M, p))));
      let moved = 0;
      N.forEach((p, k) => { for (let c = 0; c < 3; c++) if (Math.abs(p[c] - P[k][c]) > 1e-6) moved = 1; });
      if (moved && !DRY) N.forEach((p, k) => p.forEach((v, c) => bin.writeFloatLE(v, off + k * st + c * 4)));
      a.min = [0, 1, 2].map(c => Math.min(...N.map(p => p[c])));
      a.max = [0, 1, 2].map(c => Math.max(...N.map(p => p[c])));
      const idx = prim.indices != null ? readIdx(prim.indices) : [...Array(a.count).keys()];
      const key = (x, y, z) => [x, y, z].sort((p, q) => p - q).join(',');
      const seen = new Map();
      for (let k = 0; k < idx.length; k += 3) { const s = key(idx[k], idx[k + 1], idx[k + 2]); seen.set(s, (seen.get(s) || 0) + 1); }
      const ws = []; for (let k = 0; k < idx.length; k += 3) { const [p0, p1, p2] = [idx[k], idx[k + 1], idx[k + 2]].map(i => xf(M, N[i]));
        ws.push(Math.sign((p1[1] - p0[1]) * (p2[2] - p0[2]) - (p1[2] - p0[2]) * (p2[1] - p0[1]))); }
      const both = [...seen.values()].every(n => n >= 2) || (ws.includes(1) && ws.includes(-1));
      let dbl = 0;
      if (!both) {
        const all = idx.slice(); for (let k = 0; k < idx.length; k += 3) all.push(idx[k], idx[k + 2], idx[k + 1]);
        const ap = prim.extras && prim.extras.ASOBO_primitive; if (ap) ap.PrimitiveCount = all.length / 3;
        if (!DRY) {
          const data = Buffer.alloc(all.length * 2); all.forEach((v, k) => data.writeUInt16LE(v, k * 2));
          const pad = (4 - (bin.length % 4)) % 4, o = bin.length + pad;
          bin = Buffer.concat([bin, Buffer.alloc(pad), data]);
          g.buffers[0].byteLength = bin.length;
          g.bufferViews.push({ buffer: 0, byteOffset: o, byteLength: data.length, target: 34963 });
          g.accessors.push({ bufferView: g.bufferViews.length - 1, byteOffset: 0, componentType: 5123, count: all.length, type: 'SCALAR', min: [Math.min(...all)], max: [Math.max(...all)] });
          prim.indices = g.accessors.length - 1;
        }
        dbl = 1;
      }
      if (moved || dbl) changed++;
      const f = v => v.map(x => x.toFixed(4)).join(',');
      console.log(`${path.basename(path.dirname(DIR)) === 'TU154M_2024' ? '2020' : '2024'} ${clk} -> ${vis}: world ${f(lo)} .. ${f(hi)}` +
        `${moved ? ' (moved)' : ' (already in place)'}${dbl ? ' + back faces' : ''}`);
    }
  }
  if (changed && !DRY) { fs.writeFileSync(BIN, bin); fs.writeFileSync(GLTF, JSON.stringify(g)); }
}
