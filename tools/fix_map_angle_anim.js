'use strict';
const fs = require('fs'), path = require('path');
const NAME = 'XP_tu154b2_custom_gauges_console_map_angle';
const LO = -10, HI = 370, STEP = 0.5, FRAMES = 100, FPS = 24;
const CHECK = process.argv.includes('--check');

const qmul = (a, b) => [a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
  a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]];
const qconj = (a) => [-a[0], -a[1], -a[2], a[3]];
function qpow(q, t) {
  const w = Math.max(-1, Math.min(1, q[3])), ang = Math.acos(w), s = Math.sin(ang);
  if (s < 1e-9) return [0, 0, 0, 1];
  const k = Math.sin(ang * t) / s;
  return [q[0] * k, q[1] * k, q[2] * k, Math.cos(ang * t)];
}

for (const dir of process.argv.slice(2).filter((a) => !a.startsWith('--'))) {
  const G = path.join(dir, 'x0_TU154M_2024_interior.gltf'), B = path.join(dir, 'x0_TU154M_2024_interior.bin');
  const X = path.join(dir, 'TU154M_2024_interior.xml');
  const g = JSON.parse(fs.readFileSync(G, 'utf8'));
  let bin = fs.readFileSync(B);
  let xml = fs.readFileSync(X, 'utf8');
  const an = g.animations.find((a) => a.name === NAME);
  if (!an) { console.log(dir + ': animation not found'); process.exitCode = 1; continue; }
  const codeRe = new RegExp('(<ANIM_NAME>' + NAME + '</ANIM_NAME>\\s*<ANIM_CODE>\\(L:T154_gauges_console_map_angle, number\\) )(-?[\\d.]+) - (-?[\\d.]+) / ');
  const cm = codeRe.exec(xml);
  if (!cm) { console.log(dir + ': ANIM_CODE not in the plain form'); process.exitCode = 1; continue; }
  if (an.extras && an.extras.t154_mapangle) {
    const ok = +cm[2] === LO && +cm[3] === HI - LO;
    console.log(dir + ': already done, ANIM_CODE ' + (ok ? 'ok' : 'MISMATCH ' + cm[2] + ' / ' + cm[3]));
    if (!ok) process.exitCode = 1;
    continue;
  }
  if (CHECK) { console.log(dir + ': NOT fixed'); process.exitCode = 1; continue; }
  const A = +cm[2], R = +cm[3];
  const rd = (ai) => {
    const ac = g.accessors[ai], bv = g.bufferViews[ac.bufferView], n = { SCALAR: 1, VEC4: 4 }[ac.type];
    if (ac.componentType !== 5126 || !n) throw new Error('unexpected accessor ' + ai);
    const st = bv.byteStride || n * 4, base = (bv.byteOffset || 0) + (ac.byteOffset || 0), out = [];
    for (let i = 0; i < ac.count; i++) { const r = []; for (let k = 0; k < n; k++) r.push(bin.readFloatLE(base + i * st + k * 4)); out.push(n === 1 ? r[0] : r); }
    return out;
  };
  const at = (times, vals, t) => {
    let i = 0; while (i < times.length - 2 && times[i + 1] < t) i++;
    const f = Math.max(0, Math.min(1, (t - times[i]) / (times[i + 1] - times[i])));
    let b = vals[i + 1]; const a = vals[i];
    if (a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3] < 0) b = b.map((x) => -x);
    const q = a.map((x, k) => x + (b[k] - x) * f), l = Math.hypot(...q);
    return q.map((x) => x / l);
  };
  const tOf = (v) => ((v - A) / R) * FRAMES / FPS;
  const N = Math.round((HI - LO) / STEP) + 1;
  const chunks = [], views = [];
  let off = bin.length; off += (4 - (off % 4)) % 4;
  const pad = Buffer.alloc(off - bin.length);
  const addView = (buf, comp, type, count, minmax) => {
    const bvI = g.bufferViews.push({ buffer: 0, byteOffset: off, byteLength: buf.length }) - 1;
    const acc = { bufferView: bvI, componentType: comp, count, type };
    if (minmax) { acc.min = minmax[0]; acc.max = minmax[1]; }
    chunks.push(buf); off += buf.length;
    return g.accessors.push(acc) - 1;
  };
  const inp = Buffer.alloc(N * 4);
  for (let i = 0; i < N; i++) inp.writeFloatLE((i / (N - 1)) * FRAMES / FPS, i * 4);
  const inAcc = addView(inp, 5126, 'SCALAR', N, [[0], [FRAMES / FPS]]);
  const rates = [];
  for (const c of an.channels) {
    const s = an.samplers[c.sampler];
    if (c.target.path !== 'rotation') throw new Error('non-rotation channel');
    const times = rd(s.input), vals = rd(s.output);
    const q0 = at(times, vals, tOf(0)), q1 = at(times, vals, tOf(1));
    const d = qmul(q1, qconj(q0));
    rates.push((2 * Math.acos(Math.min(1, Math.abs(d[3]))) * 180 / Math.PI).toFixed(2));
    const out = Buffer.alloc(N * 16);
    for (let i = 0; i < N; i++) {
      const v = LO + i * STEP, q = qmul(qpow(d, v), q0);
      for (let k = 0; k < 4; k++) out.writeFloatLE(q[k], i * 16 + k * 4);
    }
    const outAcc = addView(out, 5126, 'VEC4', N);
    an.samplers[c.sampler] = { input: inAcc, output: outAcc, interpolation: 'LINEAR' };
  }
  bin = Buffer.concat([bin, pad, ...chunks]);
  g.buffers[0].byteLength = bin.length;
  an.extras = Object.assign({}, an.extras, { t154_mapangle: { lo: LO, hi: HI, step: STEP } });
  xml = xml.replace(codeRe, (m, p) => p + LO + ' - ' + (HI - LO) + ' / ');
  fs.writeFileSync(B, bin);
  fs.writeFileSync(G, JSON.stringify(g));
  fs.writeFileSync(X, xml);
  console.log(dir + ': re-baked ' + an.channels.length + ' tracks (deg per degree: ' + rates.join(', ') + '), ' + N + ' keys, range ' + LO + '..' + HI);
}
