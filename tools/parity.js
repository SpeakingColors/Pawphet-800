// Compare the C++ engine render against reference/engine.js for several scenarios. Run: node tools/parity.js build/pawphet_render
const { PawEngine } = require('../reference/engine.js');
const fs = require('fs'), cp = require('child_process'), os = require('os'), path = require('path');
const bin = process.argv[2] || 'build/pawphet_render';
const scen = {
  'poly chord': 'on 48 0.8\non 55 0.8\non 64 0.8\nrun 0.6\noff 48\noff 55\noff 64\nrun 0.4',
  'stack 8x': 'vmode 4\nuniVoices 8\nlayers 2\non 48 0.8\non 60 0.8\nrun 0.8',
  'stack 32x layers 8': 'vmode 4\nuniVoices 32\nlayers 8\nlayerOct 1\nuniDetune 0.6\non 48 0.8\non 55 0.8\nrun 0.6\noff 48\nrun 0.2',
  'unison+layers4': 'vmode 3\nuniVoices 6\nlayers 4\nlayerOct 1\nlayerSub 1\non 52 0.9\nrun 0.6\noff 52\nrun 0.3',
  'sync+pm': 'sync 1\npmFenv 0.4\npmOscB 0.2\naSaw 1\nbPulse 1\nres 0.6\non 45 1\nrun 0.7',
  'mono legato glide': 'vmode 2\nglide 0.3\non 50 0.8\nrun 0.2\non 57 0.8\nrun 0.3\noff 57\nrun 0.2',
  'arp hold noise': 'arp 1\narpMode 2\nmixN 0.3\non 48 0.8\non 55 0.8\non 60 0.8\nrun 1.2',
  'fx drive+chorus': 'drive 0.5\nchoMix 0.6\nchoRate 0.4\nchoDepth 0.7\non 48 0.8\non 55 0.8\nrun 0.8',
  'fx delay+reverb': 'dlyMix 0.5\ndlyDiv 3\ndlyFb 0.5\nrevMix 0.4\nrevSize 0.7\nrevPre 0.3\non 60 0.9\nrun 0.4\noff 60\nrun 1.2',
  'fx ott+pwm': 'ottAmt 0.6\npwmA 0.5\npwmB 0.4\nlfoAmt 0.5\nlfoShape 0\naPulse 1\nbPulse 1\non 52 0.9\non 59 0.9\nrun 0.9',
  'os2 lfo': 'os 2\nlfoAmt 0.6\nlfoShape 0\nlfoFilt 1\non 60 0.8\nrun 0.8',
  'fm linear B>A A>B': 'aSaw 0\naTri 1\nbSaw 0\nbTri 1\nbFreq 19\npmOscB 0.6\npmOscA 0.4\npmDestM 1\nfD 0.4\nfS 0.1\non 57 0.9\non 64 0.8\nrun 0.8',
  'fm expo + sync': 'pmExp 1\nsync 1\nbFreq 7\npmOscB 0.4\npmOscA 0.3\non 45 1\nrun 0.6',
  'matrix lfo2 menv': 'lfo2Rate 0.6\nlfo2Shape 3\nm1s 2\nm1d 6\nm1a 0.5\nm2s 5\nm2d 1\nm2a 0.3\nmeD 0.3\nm3s 6\nm3d 13\nm3a -0.4\nm4s 10\nm4d 14\nm4a 0.8\nm5s 8\nm5d 7\nm5a 0.6\non 48 0.7\non 60 0.9\nrun 0.7\noff 48\noff 60\nrun 0.3',
  'wheels lfoFM': 'mw 0.7\nat 0.5\nbend 0.5\nm1s 7\nm1d 15\nm1a 1\nm2s 9\nm2d 8\nm2a 0.5\nlfoFM 1\nlfoAmt 0.4\npmOscB 0.3\nbFreq 12\nlfo2Mode 2\non 60 0.8\nrun 0.6',
  'fx eq dyn sat opto': 'e1on 1\ne1ty 1\ne1g 6\ne1sa 2\ne1am 0.6\ne3on 1\ne3ty 0\ne3f 400\ne3g 4\ne3dy 1\ne3th -30\ne3dg -8\ne6on 1\ne6ty 6\ne6g 5\ne6sa 6\ne6am 0.5\ne8on 1\ne8ty 4\ne8f 9000\nopMix 0.8\nopPr 60\nopMode 1\non 48 0.9\non 55 0.9\nrun 0.8',
  'fx delays': 'dlyMix 0.5\ndlyType 1\ndlyMod 0.6\ndlyShim 0.4\ndlyShift 12\ndlyWide 0.5\ndlyDuck 0.5\non 60 0.9\nrun 0.3\noff 60\nrun 0.6\ndlyType 4\non 64 0.9\nrun 0.5',
  'delay free + clear': 'dlyMix 0.5\ndlySync 1\ndlyMs 180\ndlyFb 0.6\ndlyRst 1\non 60 0.9\nrun 0.25\noff 60\non 64 0.9\nrun 0.4\ndlySync 0\ndlyDiv 1\ndlyRst 2\non 67 0.8\nrun 0.9',
  'delay 1 bar clear 2 bars': 'bpm 170\ndlyMix 0.6\ndlyDiv 6\ndlyFb 0.7\ndlyRst 4\non 55 0.9\nrun 0.3\noff 55\nrun 2.6',
  'fx reverbs': 'revMix 0.5\nrevType 0\nrevShim 0.5\non 60 0.9\nrun 0.3\noff 60\nrevType 2\nrevColor 0.5\nrun 0.3\nrevType 5\nlexMix 0.6\nlexMode 3\nrevHp 200\nrevLp 8000\non 67 0.8\nrun 0.6',
  'fx multiband': 'dmMix 1\ndmAmt 0.7\ndmB2 0.5\ndmOut 2\nottAmt 0.4\ndrive 0.4\ntrans 0.5\nfuzz 0.3\ndrvMix 0.8\non 36 1\non 48 1\non 60 1\nrun 0.8',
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
