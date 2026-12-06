// Builds factory banks B to J (+ extra sounds at the end of bank A) from reference/banks.js (hand-written recipes) and
// reference/banks_import.json (translated from PurrOne and JPurrr-8000), levels every preset to a -6 dBFS peak with the
// JS engine, and injects the result between /*BANKS_BEGIN*/ and /*BANKS_END*/ in the mockup.
// usage: node tools/build_banks.js
const fs = require('fs'), path = require('path');
const root = path.join(__dirname, '..');
const src = fs.readFileSync(path.join(root, 'reference/engine.js'), 'utf8');
const { PawEngine, FX_DEF } = new Function(src + ';return {PawEngine,FX_DEF};')();
const mp = path.join(root, 'mockup/Pawphet-800_mockup.html');
let html = fs.readFileSync(mp, 'utf8');
const INIT = new Function('return ' + html.match(/const INIT = (\{[\s\S]*?\});/)[1])();
Object.assign(INIT, FX_DEF); delete INIT.revLow;
const A_NAMES = new Set([...html.matchAll(/^ \['([^']+)','[A-Z ]+','\w+',\{/gm)].map(m => m[1].toLowerCase()));
const hand = require(path.join(root, 'reference/banks.js'));            // [B..H] hand banks (index 0 = B)
const imp = JSON.parse(fs.readFileSync(path.join(root, 'reference/banks_import.json'), 'utf8'));
const NBK = 10, CAP = 128; // A..J
const NOTES = { chords: [57, 60, 64, 69], arp: [57, 60, 64], pluck: [57, 60, 64], stab: [57, 60, 64], keys: [57, 60, 64], brass: [57, 60, 64, 69], bass: [33], acid: [33], hoover: [57], lead: [69] };
const L = new Float32Array(128), R = new Float32Array(128);
// --- tiny FFT for the sound fingerprint ---
function fft(re, im) { const n = re.length; for (let i = 1, j = 0; i < n; i++) { let bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; } }
  for (let len = 2; len <= n; len <<= 1) { const a = -2 * Math.PI / len, wr = Math.cos(a), wi = Math.sin(a); for (let i = 0; i < n; i += len) { let cr = 1, ci = 0; for (let j = 0; j < len / 2; j++) { const ur = re[i + j], ui = im[i + j], vr = re[i + j + len / 2] * cr - im[i + j + len / 2] * ci, vi = re[i + j + len / 2] * ci + im[i + j + len / 2] * cr; re[i + j] = ur + vr; im[i + j] = ui + vi; re[i + j + len / 2] = ur - vr; im[i + j + len / 2] = ui - vi; const t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } } } }
const NB = 24, EDGES = [...Array(NB + 1)].map((_, i) => 40 * Math.pow(400, i / NB));
// render a preset: peak (for trim) and a fingerprint = band levels (dB, relative to the loudest band) at 4 moments + loudness curve
function analyse(ov, demo) {
  const e = new PawEngine(48000), p = Object.assign({}, INIT, ov, { trim: 0 });
  for (const k in p) e.set(k, p[k]); for (const k of e.smoothKeys) e.S[k] = e.P[k];
  e.rand = (() => { let s = 12345; return () => (s = (s * 1103515245 + 12345) >>> 0) / 4294967296; })();
  const notes = NOTES[demo] || [69], N = 48000 * 1.4 | 0, buf = new Float32Array(N); let w = 0, pk = 0, nonfinite = 0;
  notes.forEach(n => e.keyOn(n, 0.85));
  while (w < N) { if (w >= 48000 && w - 128 < 48000) notes.forEach(n => e.keyOff(n)); e.render(L, R, 128); for (let i = 0; i < 128 && w < N; i++, w++) { const a = Math.max(Math.abs(L[i]), Math.abs(R[i])); if (!isFinite(a)) nonfinite++; else if (a > pk) pk = a; buf[w] = (L[i] + R[i]) * 0.5; } }
  const fp = [];
  for (const t of [0.03, 0.2, 0.7, 1.15]) { const st = t * 48000 | 0, re = new Float64Array(4096), im = new Float64Array(4096);
    for (let i = 0; i < 4096; i++) re[i] = buf[st + i] * (0.5 - 0.5 * Math.cos(2 * Math.PI * i / 4096)); fft(re, im);
    const bands = new Array(NB).fill(1e-12); for (let k = 1; k < 2048; k++) { const f = k * 48000 / 4096; for (let b = 0; b < NB; b++) if (f >= EDGES[b] && f < EDGES[b + 1]) { bands[b] += re[k] * re[k] + im[k] * im[k]; break; } }
    bands.forEach(x => fp.push(10 * Math.log10(x))); }
  for (let s = 0; s < 14; s++) { let en = 1e-12; for (let i = s * 4800; i < (s + 1) * 4800 && i < N; i++) en += buf[i] * buf[i]; fp.push(10 * Math.log10(en)); }
  const mxv = Math.max(...fp.slice(0, NB * 4)), mxe = Math.max(...fp.slice(NB * 4)); const v = fp.map((x, i) => Math.max(-60, (i < NB * 4 ? x - mxv : x - mxe)));
  return { pk, nonfinite, v };
}
const dist = (a, b) => { let s = 0; for (let i = 0; i < a.length; i++) s += Math.abs(a[i] - b[i]); return s / a.length; };
// --- candidates in priority order: hand banks, generated families, imports ---
const cand = [];
hand.forEach((bk, i) => bk.forEach(e => cand.push({ e, prefs: [i + 1, 0, 9] })));
for (const gf of ['banks_gen.js', 'banks_gen2.js', 'banks_gen3.js']) { if (!fs.existsSync(path.join(root, 'reference', gf))) continue; const gen = require(path.join(root, 'reference', gf));
  for (const [k, bi] of [['A', 0], ['B', 1], ['C', 2], ['D', 3], ['E', 4], ['F', 5], ['G', 6], ['H', 7]]) (gen[k] || []).forEach(e => cand.push({ e, prefs: [bi, 0, 9] })); }
const B = { A: 0, FM: 1, TR: 2, HD: 3, BASS: 4, SW: 5, CHIP: 6, FX: 7, BASS2: 8, MONO: 9 };
for (const [name, cat, demo, ov, genre, srcN] of imp) {
  const fm = (ov.pmOscB || 0) > 0.05 || (ov.pmOscA || 0) > 0.05; let pref;
  if (srcN === 'PurrOne') pref = cat === 'BASS' ? (genre === 'DNB' ? [B.BASS2, B.BASS] : [B.BASS, B.BASS2]) : cat === 'FX' ? [B.FX, B.MONO] : [B.MONO, B.A];
  else if (cat === 'BASS') pref = [B.BASS, B.BASS2]; else if (cat === 'FX') pref = [B.FX, B.A]; else if (cat === 'KEYS' || fm) pref = [B.FM, B.A];
  else if (/HARD|ACID/.test(genre)) pref = [B.HD, B.TR, B.A]; else if (genre === 'AMBIENT') pref = cat === 'PADS' ? [B.FX, B.A] : [B.A, B.FX]; else pref = [B.TR, B.A];
  cand.push({ e: [name, cat, demo, ov, genre], prefs: pref });
}
// --- bank A originals (kept as they are, used only as dedupe references) ---
const AFACT = [...html.matchAll(/^ \['([^']+)','([A-Z ]+)','(\w+)',(\{.*\}),'([^']*)'\],?$/gm)].map(m => ({ name: m[1], demo: m[3], ov: new Function('return ' + m[4])() }));
const kept = AFACT.map(a => ({ name: a.name, v: analyse(a.ov, a.demo).v }));
console.error('bank A originals analysed:', kept.length);
const usedN = new Set(AFACT.map(a => a.name.toLowerCase()));
const banks = [...Array(NBK)].map(() => []); const aCount = AFACT.length;
const room = b => (b === 0 ? CAP - aCount : CAP) - banks[b].length;
let bad = 0, dupName = 0, dupSound = 0, full = 0; const dupLog = [];
const TH = +(process.env.DUP_DB || 0.6);   // mean band difference below this = same sound (0.0 to 0.5 dB pairs were true copies)
for (const c of cand) {
  const [name, cat, demo, ov, genre] = c.e; const key = name.toLowerCase();
  if (usedN.has(key)) { dupName++; continue; }
  const r = analyse(ov, demo);
  if (r.nonfinite || r.pk < 1e-4) { bad++; console.error('BAD', name); continue; }
  let best = 1e9, bestN = ''; for (const k of kept) { const d = dist(r.v, k.v); if (d < best) { best = d; bestN = k.name; } }
  if (best < TH) { dupSound++; dupLog.push(`${name} ~ ${bestN} (${best.toFixed(2)} dB)`); continue; }
  const b = c.prefs.find(x => room(x) > 0); if (b === undefined) { full++; continue; }
  const trim = Math.max(-24, Math.min(30, +(-6 - 20 * Math.log10(r.pk)).toFixed(1)));
  banks[b].push([name, cat, demo, Object.assign({}, ov, { trim }), genre || '']); usedN.add(key); kept.push({ name, v: r.v });
}
fs.writeFileSync('/tmp/dups.txt', dupLog.join('\n'));
// --- fill stage: banks A..H that still have room get real variations of their own sounds (each must pass the same
// uniqueness test). Variations change the sound itself (filter, envelope, voicing, FM, motion, space), never only the name.
const VAR = [
  ['Dark', p => ({ cutoff: cl(p.cutoff - 0.16), res: cl(p.res + 0.08) })],
  ['Bright', p => ({ cutoff: cl(p.cutoff + 0.16), envAmt: cl(p.envAmt + 0.1, -1, 1) })],
  ['Wide', p => ({ layers: Math.max(3, p.layers || 1), uniDetune: cl((p.uniDetune || 0.2) + 0.12), uniSpread: 1, choMix: cl((p.choMix || 0) + 0.2) })],
  ['Swell', p => ({ aA: Math.max(p.aA, 0.55), fA: Math.max(p.fA, 0.5), aS: Math.max(p.aS, 0.8), aR: Math.max(p.aR, 0.6) })],
  ['Pluck', p => ({ aA: 0, aD: 0.4, aS: 0, aR: 0.35, fA: 0, fD: 0.3, fS: 0, envAmt: Math.max(0.4, p.envAmt), cutoff: Math.min(p.cutoff, 0.4) })],
  ['Glide', p => ({ vmode: 2, glide: 0.12, uniVoices: p.uniVoices })],
  ['Octave', p => ({ bOct: cl((p.bOct || 0) + 1, -2, 2), mixB: Math.max(0.35, p.mixB) })],
  ['Fifth', p => ({ bFreq: 7, mixB: Math.max(0.35, p.mixB) })],
  ['FM', p => ({ pmOscB: cl((p.pmOscB || 0) + 0.25), bFreq: p.pmOscB ? p.bFreq : 12, pmDestM: 1 })],
  ['Cross FM', p => ({ pmOscA: cl((p.pmOscA || 0) + 0.2), pmOscB: cl((p.pmOscB || 0) + 0.15), bFreq: p.bFreq || 7 })],
  ['Sync', p => ({ sync: 1, bFreq: p.bFreq || 9, pmFenv: Math.max(0.3, p.pmFenv || 0), pmDestA: 1 })],
  ['Wobble', p => ({ lfo2Mode: 1, lfo2Rate: 0.5, lfo2Shape: 0, m8s: 2, m8d: 6, m8a: 0.4 })],
  ['Gated', p => ({ lfo2Mode: 1, lfo2Rate: 0.67, lfo2Shape: 4, m8s: 2, m8d: 13, m8a: -0.85 })],
  ['Vibrato', p => ({ lfoShape: 0, lfoRate: 0.55, lfoAmt: 0.12, lfoFreq: 1, lfoFilt: 0, lfoPW: 0 })],
  ['Drive', p => ({ drive: cl((p.drive || 0) + 0.45), trans: cl((p.trans || 0) + 0.15) })],
  ['Space', p => ({ revMix: cl(Math.max(p.revMix || 0, 0.42)), revSize: 0.85, dlyMix: cl(Math.max(p.dlyMix || 0, 0.25)), dlyDiv: 3 })],
  ['Pulse', p => ({ aSaw: 0, aTri: 0, aPulse: 1, aPW: 0.3, pwmA: 0.35, lfoRate: p.lfoRate })],
  ['Hollow', p => ({ aSaw: 0, aTri: 1, aPulse: 0, bSaw: 0, bPulse: 1, bPW: 0.25 })],
  ['Drop', p => ({ meA: 0, meD: 0.25, meS: 0, m7s: 5, m7d: 1, m7a: 0.35 })],
  ['Rise', p => ({ meA: 0.7, meD: 0.6, meS: 1, m7s: 5, m7d: 6, m7a: 0.45 })],
  ['Noise', p => ({ mixN: cl((p.mixN || 0) + 0.25) })],
  ['Velocity', p => ({ m6s: 6, m6d: 6, m6a: 0.45, velSens: 1 })],
];
const cl = (x, a = 0, b = 1) => Math.max(a, Math.min(b, +(+x).toFixed(3)));
let filled = 0;
for (let b = 0; b < 8; b++) {
  const bases = b === 0 ? AFACT.map(a => [a.name, null, a.demo, a.ov]).map((x, i) => { const m = html.match(new RegExp("^ \\['" + x[0].replace(/[.*+?^${}()|[\]\\]/g, '\\$&') + "','([A-Z ]+)'", 'm')); return [x[0], m ? m[1] : 'LEAD', x[2], x[3], '']; }).concat(banks[0].slice()) : banks[b].slice();
  if (!bases.length) continue;
  outer: for (let vi = 0; vi < VAR.length; vi++) for (let bi = 0; bi < bases.length; bi++) {
    if (room(b) <= 0) break outer;
    const [bn, cat, demo, bov, genre] = bases[(bi * 7 + vi * 3) % bases.length];
    const [vn, fn] = VAR[(vi + bi) % VAR.length];
    const name = bn.replace(/ \d+$/, '') + ' ' + vn; const key = name.toLowerCase(); if (usedN.has(key) || name.length > 24) continue;
    const base = Object.assign({}, INIT, bov); delete base.trim; const ov = Object.assign({}, bov); delete ov.trim; Object.assign(ov, fn(base));
    for (const k in ov) if (ov[k] === undefined) delete ov[k];
    const r = analyse(ov, demo); if (r.nonfinite || r.pk < 1e-4) continue;
    let best = 1e9; for (const k of kept) { const d = dist(r.v, k.v); if (d < best) best = d; if (best < TH) break; }
    if (best < TH) continue;
    const trim = Math.max(-24, Math.min(30, +(-6 - 20 * Math.log10(r.pk)).toFixed(1)));
    banks[b].push([name, cat, demo, Object.assign({}, ov, { trim }), genre || '']); usedN.add(key); kept.push({ name, v: r.v }); filled++;
  }
}
console.error('fill stage added', filled);

// sounds pinned to a fixed slot (for example ones rebuilt from the owner's own presets), see reference/pinned.json
if (fs.existsSync(path.join(root, 'reference/pinned.json'))) for (const pn of JSON.parse(fs.readFileSync(path.join(root, 'reference/pinned.json'), 'utf8'))) banks[pn.bank][pn.slot - 1] = pn.entry;
const leveled = banks;
const total = banks.reduce((s, b) => s + b.length, 0), dropped = dupName + dupSound + full;
console.error(`same name ${dupName}, same sound ${dupSound}, no room ${full}, bad ${bad}`);
const js = a => JSON.stringify(a).replace(/\],\["/g, '],\n ["');
const body = '/*BANKS_BEGIN*/\nconst BANK_A_EXTRA=' + js(leveled[0]) + ';\nconst FACTORY_BANKS=[\n' + leveled.slice(1).map(js).join(',\n') + '];\n/*BANKS_END*/';
html = html.replace(/\/\*BANKS_BEGIN\*\/[\s\S]*?\/\*BANKS_END\*\//, () => body);
fs.writeFileSync(mp, html);
console.log('bank sizes A..J:', [aCount + leveled[0].length, ...leveled.slice(1).map(b => b.length)].join(' '), '| presets', total, 'bad', bad, 'dropped', dropped);
