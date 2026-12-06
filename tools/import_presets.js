// Converts the user's own PurrOne and JPurrr-8000 factory sounds into Pawphet-800 presets (approximate translations,
// not heard by ear). Output: reference/banks_import.json = [[name, cat, demo, overrides, genre, source], ...]
// usage: node tools/import_presets.js <PurrOne repo> <JPurrr-8000 repo>
const fs = require('fs'), path = require('path');
const [, , PO, JP] = process.argv;
const out = [];
// names that point at real artists, songs or vendor models get word play names (house rule)
const RENAME = { 'Noisia Growl': 'Noise Ninja Growl', 'Pendulum Wall': 'Swing Wall', 'Pendulum Chug': 'Swing Chug', 'Propane Fuzz': 'Gas Flame Fuzz', 'Old School Pro-1': 'Old School Mono', 'Pro-1 Warp': 'Mono Warp', 'Pro-1 Filter FM': 'Mono Filter FM' };
const tmsInv = t => Math.max(0, Math.min(1, Math.pow(Math.max(0, Math.log10(Math.max(t, 0.001) / 0.001) / 4), 1 / 0.6)));
const r3 = x => Math.round(x * 1000) / 1000, cl = (x, a, b) => Math.max(a, Math.min(b, x));
const lfoRateInv = hz => cl(Math.log(Math.max(hz, 0.05) / 0.05) / Math.log(600), 0, 1);
// ---------- PurrOne ----------
{
  const src = fs.readFileSync(path.join(PO, 'src/Presets.h'), 'utf8') + fs.readFileSync(path.join(PO, 'src/PresetsGen.h'), 'utf8');
  const DEF = { aOct: 0, aTune: 0, aSemi: 0, aSaw: 1, aPulse: 0, aPW: 0.5, aSync: 0, bOct: 0, bTune: 0.4, bSemi: 0, bSaw: 1, bTri: 0, bPulse: 0, bPW: 0.5, bLow: 0, bKbd: 1,
    mixA: 0.7, mixB: 0.7, mixSub: 0.4, mixNoise: 0, fMode: 0, cutoff: 585, reso: 0.3, fenvAmt: 0.2, kbd: 0.5, fA: 0, fD: 0.45, fS: 0.5, fR: 0.3, aA: 0, aD: 0.45, aS: 1, aR: 0.3,
    lfoHz: 0.4, lfoSaw: 0, lfoTri: 1, lfoPulse: 0, mEnv: 0, mEnvR: 0, mOscB: 0, mOscBR: 0, mLfo: 0, mLfoR: 0, dest0: 0, dest1: 0, dest2: 0, dest3: 0, dest4: 0, wheel: 0, glide: 0,
    drive: 0, xstr: 0.49, fuzz: 0.37, verbMix: 0.12, verbSize: 0.9, uniVoices: 0, uniDetune: 0.5477 };
  const re = /\{ "([^"]+)", "([^"]+)", \{([^}]*(?:\}[^}]*)*?)\} \}/g;
  const lineRe = /^\s*\{ "([^"]+)", "([^"]+)", \{ (.*?) \}(?:, "[^"]*")? \},?\s*$/gm;
  let m, n = 0, skipped = 0;
  const tPO = k => 0.002 * Math.pow(3000, k);
  while ((m = lineRe.exec(src))) {
    const [, name, cat0, body] = m; n++;
    if (cat0 === 'Init' || cat0 === 'Seq') { skipped++; continue; }
    const v = Object.assign({}, DEF); for (const kv of body.matchAll(/\{"(\w+)", (-?[\d.]+)f\}/g)) v[kv[1]] = +kv[2];
    if (v.fMode !== 0 || v.bLow) { skipped++; continue; }   // HP/BP filter and sub-audio B have no Pawphet equivalent
    const o = {};
    o.aOct = cl(Math.round(v.aOct) - 1, -2, 2); o.bOct = cl(Math.round(v.bOct) - 1, -2, 2);
    const ta = v.aTune + v.aSemi, tb = v.bTune + v.bSemi;
    o.aFreq = Math.round(ta); o.aFine = r3(cl(ta - Math.round(ta), -0.5, 0.5)); o.bFreq = Math.round(tb); o.bFine = r3(cl(tb - Math.round(tb), -0.5, 0.5));
    o.aSaw = v.aSaw ? 1 : 0; o.aPulse = v.aPulse ? 1 : 0; o.aTri = 0; if (!o.aSaw && !o.aPulse) o.aTri = 1; o.aPW = r3(v.aPW); o.sync = v.aSync ? 1 : 0;
    o.bSaw = v.bSaw ? 1 : 0; o.bTri = v.bTri ? 1 : 0; o.bPulse = v.bPulse ? 1 : 0; o.bPW = r3(v.bPW); o.bKbd = v.bKbd ? 1 : 0;
    const any = (o.aSaw || o.aPulse) ? 1 : 0; o.mixA = r3(any ? v.mixA : 0); o.mixB = r3((o.bSaw || o.bTri || o.bPulse) ? v.mixB : 0); o.mixN = r3(v.mixNoise);
    if (!o.aSaw && !o.aPulse && v.mixSub > 0.2) { o.aTri = 0; o.aPulse = 1; o.aOct = cl(o.aOct - 1, -2, 2); o.mixA = r3(Math.min(1, v.mixSub)); }   // sub only: square an octave down
    else if (v.mixSub > 0.3) { o.layers = 2; o.layerSub = 1; }
    o.cutoff = r3(cl(Math.log(v.cutoff / 20) / Math.log(1000), 0, 1)); o.res = r3(v.reso); o.envAmt = r3(v.fenvAmt); o.kbd = r3(v.kbd);
    o.fA = r3(tmsInv(tPO(v.fA))); o.fD = r3(tmsInv(tPO(v.fD))); o.fS = r3(v.fS); o.fR = r3(tmsInv(tPO(v.fR)));
    o.aA = r3(tmsInv(tPO(v.aA))); o.aD = r3(tmsInv(tPO(v.aD))); o.aS = r3(v.aS); o.aR = r3(tmsInv(tPO(v.aR)));
    o.lfoRate = r3(lfoRateInv(v.lfoHz)); o.lfoShape = v.lfoSaw ? 3 : v.lfoPulse ? 4 : 1; o.lfoAmt = 0;
    o.glide = r3(v.glide); o.vmode = v.glide > 0.02 ? 2 : 1;
    if (v.uniVoices > 0) { o.layers = Math.min(4, Math.round(v.uniVoices) + 1); o.uniDetune = r3(0.15 + 0.4 * v.uniDetune); }
    // Pro-One style mod routing -> Pawphet matrix (exact scaling where it maps), OSC B -> expo FM
    const slots = [], DST = [[2, 0.5], [4, 0.889], [3, 0.5], [5, 0.889], [6, 1]];
    const srcs = [['mEnv', 3], ['mLfo', 1]];
    for (const [k, sid] of srcs) {
      const r = v[k + 'R']; if (!r || v[k] <= 0) continue;
      const amt = r === 1 ? v[k] : v[k] * v.wheel;
      for (let d = 0; d < 5; d++) if (v['dest' + d] === r && amt > 0) slots.push([sid, DST[d][0], r3(cl(amt * DST[d][1], -1, 1))]);
      if (r === 2 && k === 'mLfo') for (let d = 0; d < 5; d++) if (v['dest' + d] === 2) { slots.push([7, 15, 1]); o.lfoAmt = 0; break; }
    }
    if (v.mOscBR && v.mOscB > 0) {
      const amt = v.mOscBR === 1 ? v.mOscB : v.mOscB * v.wheel;
      if (amt > 0 && (v.dest0 === v.mOscBR || v.dest4 === v.mOscBR)) { o.pmExp = 1; o.pmOscB = r3(cl(amt * (v.dest0 === v.mOscBR ? 0.4 : 0.15), 0, 1)); if (v.dest4 === v.mOscBR) o.pmDestF = 1; }
    }
    slots.slice(0, 8).forEach((s, i) => { o['m' + (i + 1) + 's'] = s[0]; o['m' + (i + 1) + 'd'] = s[1]; o['m' + (i + 1) + 'a'] = s[2]; });
    // FX
    if (v.drive > 0.05 || v.xstr > 0.6 || v.fuzz > 0.5) { o.drive = r3(v.drive * 0.5); o.trans = r3(Math.max(0, v.xstr - 0.4) * 0.6); o.fuzz = r3(Math.max(0, v.fuzz - 0.3) * 0.4); }
    if (v.verbMix > 0.05) { o.revMix = r3(Math.min(0.5, v.verbMix)); o.revSize = r3(cl((v.verbSize - 0.2) / 3.8, 0.1, 1)); }
    o.drift = 0.25;
    const cat = cat0 === 'Lead' ? 'LEAD' : cat0 === 'FX' ? 'FX' : cat0 === 'Arp' ? 'PLUCK' : 'BASS';
    const demo = cat === 'LEAD' ? 'lead' : cat === 'FX' ? 'lead' : cat === 'PLUCK' ? 'arp' : (v.reso > 0.65 && v.fenvAmt > 0.4 ? 'acid' : 'bass');
    const genre = cat0 === 'DnB' ? 'DNB' : '';
    out.push([name, cat, demo, o, genre, 'PurrOne']);
  }
  console.error('PurrOne', n, 'read,', skipped, 'skipped,', out.length, 'kept');
}
// ---------- JPurrr-8000 ----------
{
  const d = JSON.parse(fs.readFileSync(path.join(JP, 'data/factory.json'), 'utf8')).presets;
  const pdef = {}; for (const m of fs.readFileSync(path.join(JP, 'core/src/params_gen.cpp'), 'utf8').matchAll(/\{"(\w+)", PType::\w+, "[^"]*", (-?\d+), (-?\d+), (-?\d+)/g)) pdef[m[1]] = +m[4];
  const tA = v => 0.002 * Math.pow(1500, v / 127), tD = v => 0.01 * Math.pow(400, v / 127), tR = v => 0.01 * Math.pow(500, v / 127), tPA = v => 0.001 * Math.pow(2000, v / 127), tPD = v => 0.01 * Math.pow(300, v / 127);
  let kept = 0, skip = 0;
  const CAT = { Lead: 'LEAD', Bass: 'BASS', Pluck: 'PLUCK', Pad: 'PADS', FX: 'FX', Chord: 'CHORD', Bell: 'KEYS', Keys: 'KEYS', Brass: 'BRASS' };
  const DEMO = { Lead: 'lead', Bass: 'bass', Pluck: 'pluck', Pad: 'chords', FX: 'lead', Chord: 'stab', Bell: 'keys', Keys: 'keys', Brass: 'brass' };
  for (const p of d) {
    if (!CAT[p.type]) { skip++; continue; }
    const v = Object.assign({}, pdef, p.v), o = {};
    if (![2, 5, 6, 7].includes(v.ft)) { skip++; continue; }        // only the low-pass types translate
    const w1 = v.o1w, w2 = v.o2w === 4 && !v.o2ss ? 1 : v.o2w;
    o.aSaw = [0, 3, 5].includes(w1) ? 1 : 0; o.aTri = [1, 6].includes(w1) ? 1 : 0; o.aPulse = w1 === 4 ? 1 : 0;
    o.bSaw = [1, 4].includes(w2) ? 1 : 0; o.bTri = w2 === 2 ? 1 : 0; o.bPulse = w2 === 0 ? 1 : 0; o.bPW = r3(cl(v.o2c1 / 127, 0.05, 0.95)); o.pwmB = r3(v.o2c2 / 127 * 0.6);
    const b = (v.ob + 64) / 127; o.mixA = r3(w1 === 2 ? 0 : Math.min(1, 2 * (1 - b)) * 0.7); o.mixB = r3(w2 === 3 ? 0 : Math.min(1, 2 * b) * 0.7);
    o.mixN = r3((w1 === 2 ? Math.min(1, 2 * (1 - b)) : 0) * 0.5 + (w2 === 3 ? Math.min(1, 2 * b) : 0) * 0.5);
    if (w1 === 0 || w2 === 4) { o.layers = 4; o.uniDetune = r3(0.12 + 0.45 * v.o1c1 / 127); }
    const semi = v.o2wide ? 12 * Math.round(v.o2r / 6) : v.o2r + (v.o2f * 50 / 64) / 100;
    o.bFreq = cl(Math.round(semi), -24, 24); o.bFine = r3(cl(semi - Math.round(semi), -0.5, 0.5)); o.aFine = 0;
    o.aOct = cl(v.os, -2, 2); o.bOct = cl(v.os, -2, 2); o.sync = v.sync && w2 !== 3 && w2 !== 4 ? 1 : 0;
    if (v.ox > 0 && w1 !== 0 && w1 !== 2) { o.pmExp = 1; o.pmOscB = r3(cl(v.ox / 127 * 0.6, 0, 1)); }
    o.cutoff = r3(v.fc / 127); o.res = r3(v.fr / 127 * 0.95); o.envAmt = r3(cl(v.fe / 64 * 5 / 6, -1, 1)); o.kbd = r3(cl(v.fk >= 0 ? v.fk / 32 : 0, 0, 1));
    o.fA = r3(tmsInv(tA(v.fea))); o.fD = r3(tmsInv(tD(v.fed))); o.fS = r3(v.fes / 127); o.fR = r3(tmsInv(tR(v.fer)));
    o.aA = r3(tmsInv(tA(v.aea))); o.aD = r3(tmsInv(tD(v.aed))); o.aS = r3(v.aes / 127); o.aR = r3(tmsInv(tR(v.aer)));
    o.lfoShape = [1, 2, 4, 5][v.l1w] ?? 1; o.lfoRate = r3(lfoRateInv(0.05 * Math.pow(1000, v.l1r / 127))); o.lfoAmt = 0;
    const slots = [], pd = v.od === 1 ? 3 : v.od === 2 ? 8 : 1;
    if (v.ol) slots.push([1, pd, r3(cl(pd === 8 ? v.ol / 64 : v.ol / 64 * 12 / 24, -1, 1))]);
    if (v.fl) slots.push([1, 6, r3(cl(v.fl / 64 * 4 * 12 / 60, -1, 1))]);
    if (v.al) slots.push([1, 13, r3(cl(v.al / 64, -1, 1))]);
    if (v.pd) { o.meA = r3(tmsInv(tPA(v.pa))); o.meD = r3(tmsInv(tPD(v.pdd))); o.meS = 0; slots.push([5, pd, r3(cl(pd === 8 ? v.pd / 64 : v.pd / 64 * 12 / 24, -1, 1))]); }
    slots.forEach((s, i) => { o['m' + (i + 1) + 's'] = s[0]; o['m' + (i + 1) + 'd'] = s[1]; o['m' + (i + 1) + 'a'] = s[2]; });
    o.vmode = v.uni ? 4 : v.leg ? 2 : v.mono ? 1 : 0; if (v.uni) { o.uniVoices = 4; o.uniDetune = r3(0.15 + 0.4 * (v.ud || 0) / 127); }
    o.glide = v.pon ? r3(v.pt / 127) : 0;
    if (v.dl > 0) { o.dlyMix = r3(v.dl / 127 * 0.5); o.dlyFb = r3(cl(v.dfb / 127, 0, 0.8)); }
    if (v.xl > 0) { if (v.xt === 12) o.drive = r3(v.xl / 127 * 0.5); else o.choMix = r3(v.xl / 127 * 0.6); }
    const g = (p.genres || [])[0] || '';
    out.push([p.name, CAT[p.type], DEMO[p.type], o, g.toUpperCase(), 'JPurrr-8000']); kept++;
  }
  console.error('JPurrr-8000', d.length, 'read,', skip, 'skipped,', kept, 'kept');
}
out.forEach(e => { if (RENAME[e[0]]) e[0] = RENAME[e[0]]; });
fs.writeFileSync(path.join(__dirname, '../reference/banks_import.json'), JSON.stringify(out));
