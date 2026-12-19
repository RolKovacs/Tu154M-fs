'use strict';
const fs = require('fs'), path = require('path');
const args = process.argv.slice(2);
const dir = args.find(a => !a.startsWith('--'));
const DRY = args.includes('--dry');
const ANIM = 'XP_tu154b2_custom_gauges_fuel_fuel_meter_mech';
const NEW_LO = -20000, NEW_HI = 60000, ROT_STEP_DEG = 20;

const GLTF = path.join(dir, 'x0_TU154M_2024_interior.gltf'), BIN = path.join(dir, 'x0_TU154M_2024_interior.bin');
const XML = path.join(dir, 'TU154M_2024_interior.xml');
const g = JSON.parse(fs.readFileSync(GLTF, 'utf8'));
const bin = fs.readFileSync(BIN);
let xml = fs.readFileSync(XML, 'utf8');

const RE_CODE = new RegExp('(<ANIM_NAME>' + ANIM + '</ANIM_NAME>\\s*<ANIM_CODE>\\((L:[A-Za-z0-9_]+, number)\\) )(-?[0-9.]+) - (-?[0-9.]+) / ([0-9.]+) \\* 0 max ([0-9.]+) min');
const m = xml.match(RE_CODE);
if (!m) { console.error('anim code not found / not plain'); process.exit(1); }
const A = +m[3], B = +m[4], F = +m[5], T = F / 24;
const an = g.animations.find(a => a.name === ANIM);
if (!an) { console.error('animation not found'); process.exit(1); }
if (an.extras && an.extras.t154_fm_range) { console.log('already done'); process.exit(0); }

const NC = { SCALAR: 1, VEC3: 3, VEC4: 4 };
function readAcc(i) {
  const a = g.accessors[i], bv = g.bufferViews[a.bufferView], n = NC[a.type];
  const stride = bv.byteStride || n * 4, off = (bv.byteOffset || 0) + (a.byteOffset || 0), out = [];
  for (let k = 0; k < a.count; k++) { const r = []; for (let j = 0; j < n; j++) r.push(bin.readFloatLE(off + k * stride + j * 4)); out.push(r); }
  return out;
}
const chunks = [];
let binLen = bin.length;
function addAcc(rows, type) {
  const n = NC[type], buf = Buffer.alloc(rows.length * n * 4);
  rows.forEach((r, k) => r.forEach((v, j) => buf.writeFloatLE(v, (k * n + j) * 4)));
  const pad = (4 - (binLen % 4)) % 4;
  if (pad) { chunks.push(Buffer.alloc(pad)); binLen += pad; }
  g.bufferViews.push({ buffer: 0, byteOffset: binLen, byteLength: buf.length });
  chunks.push(buf); binLen += buf.length;
  const acc = { bufferView: g.bufferViews.length - 1, componentType: 5126, count: rows.length, type };
  if (type === 'SCALAR') { acc.min = [Math.min(...rows.map(r => r[0]))]; acc.max = [Math.max(...rows.map(r => r[0]))]; }
  g.accessors.push(acc);
  return g.accessors.length - 1;
}
const qmul = (a, b) => [a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
  a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]];
const qinv = q => { const n = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]; return [-q[0] / n, -q[1] / n, -q[2] / n, q[3] / n]; };
const qnorm = q => { const n = Math.hypot(...q); return q.map(x => x / n); };
const qdot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
function qangle(d) { d = d[3] < 0 ? d.map(x => -x) : d; return 2 * Math.atan2(Math.hypot(d[0], d[1], d[2]), d[3]); }
function qpow(d, s) {
  d = d[3] < 0 ? d.map(x => -x) : d;
  const ang = qangle(d), sn = Math.hypot(d[0], d[1], d[2]);
  if (sn < 1e-12) return [0, 0, 0, 1];
  const ax = [d[0] / sn, d[1] / sn, d[2] / sn], h = ang * s / 2;
  return [ax[0] * Math.sin(h), ax[1] * Math.sin(h), ax[2] * Math.sin(h), Math.cos(h)];
}
function slerp(a, b, t) { if (qdot(a, b) < 0) b = b.map(x => -x); return qnorm(qmul(a, qpow(qmul(qinv(a), b), t))); }

const plans = [];
for (const ch of an.channels) {
  if (ch.target.path !== 'rotation') { console.error('unexpected channel ' + ch.target.path); process.exit(1); }
  const s = an.samplers[ch.sampler];
  const ti = readAcc(s.input).map(r => r[0]), out = readAcc(s.output), n = out.length;
  const vals = ti.map(t => A + t / T * B);
  const k0 = 0, v0 = vals[k0], v1 = vals[k0 + 1];
  const rate = qangle(qmul(qinv(out[k0]), out[k0 + 1])) * 180 / Math.PI / Math.abs(v1 - v0);
  const at = v => slerp(out[k0], out[k0 + 1], (v - v0) / (v1 - v0));
  const chk = qangle(qmul(qinv(at(vals[n - 1])), out[n - 1])) * 180 / Math.PI;
  if (!(rate > 0) || chk > 0.1) { console.error(`${g.nodes[ch.target.node].name}: not a straight track (rate ${rate}, end err ${chk} deg)`); process.exit(1); }
  const steps = Math.ceil(rate * (NEW_HI - NEW_LO) / ROT_STEP_DEG);
  const rows = [], times = [];
  for (let i = 0; i <= steps; i++) { const v = NEW_LO + (NEW_HI - NEW_LO) * i / steps; times.push([T * i / steps]); rows.push(at(v)); }
  for (let i = 1; i < rows.length; i++) if (qdot(rows[i - 1], rows[i]) < 0) rows[i] = rows[i].map(x => -x);
  plans.push({ s, times, rows });
  console.log(`${g.nodes[ch.target.node].name}: ${rate.toFixed(5)} deg/kg, ${n} -> ${rows.length} keys over [${NEW_LO}..${NEW_HI}] (was [${A}..${A + B}])`);
}
if (DRY) process.exit(0);
for (const p of plans) { p.s.input = addAcc(p.times, 'SCALAR'); p.s.output = addAcc(p.rows, 'VEC4'); }
an.extras = Object.assign({}, an.extras, { t154_fm_range: 1 });
xml = xml.replace(RE_CODE, (all, pre, lv, a, b, f, f2) => `${pre}${NEW_LO} - ${NEW_HI - NEW_LO} / ${f} * 0 max ${f2} min`);
const nb = Buffer.concat([bin, ...chunks]);
g.buffers[0].byteLength = nb.length;
fs.writeFileSync(BIN, nb);
fs.writeFileSync(GLTF, JSON.stringify(g));
fs.writeFileSync(XML, xml);
console.log(`written: bin ${bin.length} -> ${nb.length} bytes, gltf, xml`);
