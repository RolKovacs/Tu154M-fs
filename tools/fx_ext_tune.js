const fs = require('fs'), path = require('path');
const T = {
  2020: { T154_Landing: [0.2, 0], T154_Taxi: [0.25, 0], T154_TaxiWing: [0.25, 0], T154_Wing: [0.5, 0], T154_Logo: [1, 0] },
  2024: { T154_Landing: [10, null], T154_Taxi: [40, null], T154_TaxiWing: [30, null] },
};
const sim = process.argv[2], tab = T[sim];
if (!tab) { console.log('usage: fx_ext_tune.js <2020|2024> <effects dir>...'); process.exit(2); }
let bad = 0;
for (const dir of process.argv.slice(3)) {
  let n = 0;
  for (const [name, [k, vol]] of Object.entries(tab)) {
    const p = path.join(dir, name + '.fx');
    if (!fs.existsSync(p)) { console.log(`${p}: missing`); bad = 3; continue; }
    let t = fs.readFileSync(p, 'utf8');
    const old = t.match(/^; T154_FXEXT \S+ x([0-9.]+).*$/m);
    if (old) {
      if (old[0].includes(` ${sim} x${k}`)) continue;
      t = t.replace(/^(Intensity=)([0-9.]+)/m, (m, a, v) => a + +(parseFloat(v) / parseFloat(old[1])).toPrecision(4)).replace(/\r?\n; T154_FXEXT.*$/m, '');
    }
    let hit = 0;
    t = t.replace(/^(Intensity=)([0-9.]+)/m, (m, a, v) => { hit++; return a + +(parseFloat(v) * k).toPrecision(4); });
    if (vol !== null) t = t.replace(/^(Volumetric=)[0-9.]+/m, `$1${vol}`);
    if (!hit) { console.log(`${p}: no Intensity`); bad = 3; continue; }
    t = t.replace(/\s*$/, '') + `\r\n; T154_FXEXT ${sim} x${k}${vol !== null ? ' vol ' + vol : ''} (tools/fx_ext_tune.js)\r\n`;
    fs.writeFileSync(p, t); n++;
  }
  console.log(`${dir}: ${n} fx tuned for ${sim}`);
}
process.exit(bad);
