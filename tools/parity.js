// Compare the C++ engine render against reference/engine.js for several scenarios. Run: node tools/parity.js build/pawphet_render
const { PawEngine } = require('../reference/engine.js');
const fs = require('fs'), cp = require('child_process'), os = require('os'), path = require('path');
const bin = process.argv[2] || 'build/pawphet_render';
const scen = {
  'poly chord': 'on 48 0.8\non 55 0.8\non 64 0.8\nrun 0.6\noff 48\noff 55\noff 64\nrun 0.4',
  'stack 8x': 'vmode 4\nuniVoices 8\nlayers 2\non 48 0.8\non 60 0.8\nrun 0.8',
  'unison+layers4': 'vmode 3\nuniVoices 6\nlayers 4\nlayerOct 1\nlayerSub 1\non 52 0.9\nrun 0.6\noff 52\nrun 0.3',
  'sync+pm': 'sync 1\npmFenv 0.4\npmOscB 0.2\naSaw 1\nbPulse 1\nres 0.6\non 45 1\nrun 0.7',
  'mono legato glide': 'vmode 2\nglide 0.3\non 50 0.8\nrun 0.2\non 57 0.8\nrun 0.3\noff 57\nrun 0.2',
  'arp hold noise': 'arp 1\narpMode 2\nmixN 0.3\non 48 0.8\non 55 0.8\non 60 0.8\nrun 1.2',
  'fx drive+chorus': 'drive 0.5\nchoMix 0.6\nchoRate 0.4\nchoDepth 0.7\non 48 0.8\non 55 0.8\nrun 0.8',
  'fx delay+reverb': 'dlyMix 0.5\ndlyDiv 3\ndlyFb 0.5\nrevMix 0.4\nrevSize 0.7\nrevPre 0.3\non 60 0.9\nrun 0.4\noff 60\nrun 1.2',
  'fx ott+pwm': 'ottAmt 0.6\npwmA 0.5\npwmB 0.4\nlfoAmt 0.5\nlfoShape 0\naPulse 1\nbPulse 1\non 52 0.9\non 59 0.9\nrun 0.9',
  'os2 lfo': 'os 2\nlfoAmt 0.6\nlfoShape 0\nlfoFilt 1\non 60 0.8\nrun 0.8',
};
let ok = true;
for (const name in scen) {
  const txt = scen[name]; const tmp = path.join(os.tmpdir(), 'paw_' + Date.now());
  fs.writeFileSync(tmp + '.txt', txt); cp.execFileSync(bin, [tmp + '.txt', tmp + '.f32']);
  const c = new Float32Array(fs.readFileSync(tmp + '.f32').buffer.slice(0));
  const e = new PawEngine(44100); const out = [];
  for (const line of txt.split('\n')) {
    const [a, b, c2] = line.split(' ');
    if (a === 'on') e.keyOn(+b, +c2); else if (a === 'off') e.keyOff(+b);
    else if (a === 'run') { const tot = Math.floor(+b * 44100); for (let i = 0; i < tot; i += 128) { const n = Math.min(128, tot - i); const L = new Float32Array(n), R = new Float32Array(n); e.render(L, R, n); for (let j = 0; j < n; j++) out.push(L[j], R[j]); } }
    else e.set(a, +b);
  }
  let se = 0, sr = 0, mx = 0; const N = Math.min(out.length, c.length);
  for (let i = 0; i < N; i++) { const d = out[i] - c[i]; se += d * d; sr += out[i] * out[i]; mx = Math.max(mx, Math.abs(d)); }
  const rms = Math.sqrt(sr / N), err = Math.sqrt(se / N); const snr = 20 * Math.log10(rms / (err + 1e-12));
  const good = out.length === c.length && snr > 40;
  if (!good) ok = false;
  console.log(name.padEnd(20), 'len', out.length === c.length ? 'ok' : out.length + '/' + c.length, 'rms', (20 * Math.log10(rms)).toFixed(1) + ' dB', 'diff', snr.toFixed(1) + ' dB below', 'max', mx.toExponential(1), good ? 'PASS' : 'FAIL');
}
process.exit(ok ? 0 : 1);
