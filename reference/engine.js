// Pawphet-800 engine v1 (mockup). Same maths will be ported to the C++ core.
// Smoothness: PolyBLEP saw/pulse, leaky-integrated BLEP square for triangle,
// 2x or 4x oversampled voices, ZDF ladder with soft feedback saturation,
// exponential analog-style envelopes, 10 ms parameter smoothing, 3 ms steal fades,
// Kaiser FIR decimation, smooth-knee safety clip after the meter tap.
// ---------- Purrrverb engines (JS port of SpeakingColors/Purrrverb src/Reverb.h; C++ copy lives in include/pawphet/PurrrReverb.h) ----------
class PDL { constructor(max) { this.buf = new Float32Array(max + 4); this.w = 0; }
  clear() { this.buf.fill(0); }
  keepRecent(K) { const n = this.buf.length; K = Math.min(K, n); const s = (this.w - K + n) % n; if (s <= this.w) { this.buf.fill(0, 0, s); this.buf.fill(0, this.w, n); } else this.buf.fill(0, this.w, s); }
  push(x) { this.buf[this.w] = x; this.w = (this.w + 1) % this.buf.length; }
  read(d) { const n = this.buf.length; let p = this.w - d; while (p < 0) p += n; const i = Math.floor(p), j = (i + 1) % n, f = p - i; return this.buf[i % n] * (1 - f) + this.buf[j] * f; }
  readInt(d) { const n = this.buf.length; return this.buf[(this.w + n - d) % n]; } capacity() { return this.buf.length - 4; } }
class PAP { constructor(len, maxMod) { this.len = len; this.dl = new PDL(len + (maxMod || 0) + 2); }
  clear() { this.dl.clear(); } readInt(d) { return this.dl.readInt(d); }
  tick(x, g, mod) { const d = this.dl.read(this.len + (mod || 0)), v = x - g * d; this.dl.push(v); return d + g * v; } }
const pcl01 = v => Math.max(0, Math.min(1, v));
const pLcg = s => (Math.imul(s, 1664525) + 1013904223) >>> 0;
class PlateRev {
  constructor(sr) { this.sr = sr; this.k = sr / 29761; const sc = n => this.sc(n);
    this.pre = new PDL(Math.trunc(0.5 * sr)); this.inn = [142, 107, 379, 277].map(n => new PAP(sc(n)));
    this.ap1 = []; this.d1 = []; this.ap2 = []; this.d2 = [];
    for (let b = 0; b < 2; b++) { this.ap1.push(new PAP(sc(b ? 908 : 672), 64)); this.d1.push(new PDL(sc(b ? 4217 : 4453) + 8)); this.ap2.push(new PAP(sc(b ? 2656 : 1800), sc(300))); this.d2.push(new PDL(sc(b ? 3163 : 3720) + 8)); }
    this.lp = [0, 0]; this.fb = [0, 0]; this.lfo = 0; this.oL = 0; this.oR = 0; }
  sc(n) { return Math.max(2, Math.round(n * this.k)); }
  process(inL, inR, p) { const sr = this.sr, k = this.k, sc = n => this.sc(n);
    this.pre.push(0.5 * (inL + inR));
    let x = p.preDelayMs > 0 ? this.pre.read(Math.max(1, p.preDelayMs * 0.001 * sr)) : this.pre.readInt(1);
    const damp = Math.exp(-2 * Math.PI * p.dampHz / sr);
    x = this.inn[0].tick(x, 0.75); x = this.inn[1].tick(x, 0.75); x = this.inn[2].tick(x, 0.625); x = this.inn[3].tick(x, 0.625);
    const decay = Math.min(0.97, 0.2 + 0.77 * p.decay);
    this.lfo += 2 * Math.PI * 0.8 / sr; if (this.lfo > 6.2831853) this.lfo -= 6.2831853;
    const mod = p.modDepth * 16 * k * Math.sin(this.lfo); const nb = [0, 0];
    for (let b = 0; b < 2; b++) {
      const inp = x + decay * this.fb[1 - b]; const s = this.ap1[b].tick(inp, -0.7, b ? -mod : mod); this.d1[b].push(s);
      const v = this.d1[b].read(sc(b ? 4217 : 4453)); this.lp[b] = v * (1 - damp) + this.lp[b] * damp;
      const t = this.ap2[b].tick(this.lp[b] * decay, 0.5); this.d2[b].push(t); nb[b] = this.d2[b].read(sc(b ? 3163 : 3720));
    }
    this.fb[0] = nb[0]; this.fb[1] = nb[1];
    const d1 = this.d1, d2 = this.d2, a2 = this.ap2;
    this.oL = 0.3 * (d1[0].readInt(sc(266)) + d1[0].readInt(sc(2974)) - a2[0].readInt(sc(1913)) + d2[0].readInt(sc(1996)) - d1[1].readInt(sc(1990)) - a2[1].readInt(sc(187)) - d2[1].readInt(sc(1066)));
    this.oR = 0.3 * (d1[1].readInt(sc(353)) + d1[1].readInt(sc(3627)) - a2[1].readInt(sc(1228)) + d2[1].readInt(sc(2673)) - d1[0].readInt(sc(2111)) - a2[0].readInt(sc(335)) - d2[0].readInt(sc(121))); } }
const HALL_LINES = [29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 71.3], HALL_DIFF = [5.1, 7.7, 11.3, 13.9];
class HallRev {
  constructor(sr) { this.sr = sr; this.dl = []; for (let i = 0; i < 8; i++) this.dl.push(new PDL(Math.trunc(0.25 * sr)));
    this.dfL = HALL_DIFF.map(v => new PAP(Math.trunc(v * 0.001 * sr))); this.dfR = HALL_DIFF.map(v => new PAP(Math.trunc((v + 1.7) * 0.001 * sr))); this.pre = new PDL(Math.trunc(0.5 * sr));
    this.lp = new Float64Array(8); this.y = new Float64Array(8); this.ph = 0; this.oL = 0; this.oR = 0; }
  process(inL, inR, p) { const sr = this.sr; this.pre.push(0.5 * (inL + inR));
    const x = p.preDelayMs > 0 ? this.pre.read(Math.max(1, p.preDelayMs * 0.001 * sr)) : this.pre.readInt(1);
    let dl = x, dr = x; for (let i = 0; i < 4; i++) { dl = this.dfL[i].tick(dl, 0.6); dr = this.dfR[i].tick(dr, 0.6); }
    const rt60 = 0.3 + 9.7 * p.decay * p.decay, damp = Math.exp(-2 * Math.PI * p.dampHz / sr);
    this.ph += 2 * Math.PI * 0.37 / sr; if (this.ph > 6.2831853) this.ph -= 6.2831853;
    const y = this.y; let sum = 0;
    for (let i = 0; i < 8; i++) { let len = HALL_LINES[i] * 0.001 * sr * p.size; len = Math.min(len, this.dl[i].capacity() - 40);
      const mod = p.modDepth * 6 * Math.sin(this.ph * (1 + 0.13 * i) + i); const v = this.dl[i].read(Math.max(2, len + mod));
      const g = Math.pow(10, -3 * (len / sr) / rt60); this.lp[i] = v * (1 - damp) + this.lp[i] * damp; y[i] = this.lp[i] * g; sum += y[i]; }
    const mix = sum * (2 / 8); for (let i = 0; i < 8; i++) this.dl[i].push(y[i] - mix + (i % 2 ? dr : dl) * 0.5);
    let oL = 0, oR = 0; for (let i = 0; i < 8; i++) { const v = y[i] * (i & 2 ? -1 : 1); if (i % 2) oR += v; else oL += v; }
    this.oL = oL * 0.5; this.oR = oR * 0.5; } }
class VelvetRev { constructor(sr) { this.a = new HallRev(sr); this.b = new HallRev(sr); this.k = 1 - Math.exp(-6.2831853 * 1200 / sr); this.loL = 0; this.loR = 0; this.pa = {}; this.pb = {}; this.oL = 0; this.oR = 0; }
  process(inL, inR, p) { const pa = Object.assign(this.pa, p), pb = Object.assign(this.pb, p); pb.size = p.size * 1.37; pb.modDepth = Math.min(1, p.modDepth * 1.5 + 0.15); pa.dampHz = p.dampHz; pb.dampHz = p.dampHz * 0.8;
    this.a.process(inL, inR, pa); this.b.process(inR, inL, pb); let oL = 0.6 * (this.a.oL + this.b.oL), oR = 0.6 * (this.a.oR + this.b.oR);
    const t = Math.max(-1, Math.min(1, p.color)) * 0.7; this.loL += this.k * (oL - this.loL); this.loR += this.k * (oR - this.loR);
    this.oL = this.loL * (1 - t) + (oL - this.loL) * (1 + t); this.oR = this.loR * (1 - t) + (oR - this.loR) * (1 + t); } }
const LEX_MODES = [[1, 0.25, 0, 1, 1, 1], [1, 1, 0, 1, 1, 1], [0.55, 0.3, 0.9, 0.25, 0.2, 0.66], [0.72, 0.4, 0.8, 1.2, 0.3, 0.52], [0.42, 0.15, 0.7, 1.4, 0.2, 0.41]];
const LEX_LINES = [31.3, 37.9, 43.1, 47.9, 53.9, 61.1, 67.3, 73.9], LEX_AP = [5.3, 7.1, 8.9, 10.7, 6.1, 9.7, 11.3, 12.9], LEX_DIFF = [4.7, 6.9, 10.3, 14.3], LEX_EARLY = [11, 17.5, 26, 38], LEX_EG = [0.8, 0.65, 0.5, 0.4], LEX_LEVEL = 1.9;
class LexRev {
  constructor(sr) { this.sr = sr; this.dl = []; this.ap = [];
    for (let i = 0; i < 8; i++) { this.dl.push(new PDL(Math.trunc(0.32 * sr))); this.ap.push(new PAP(Math.trunc(LEX_AP[i] * 0.001 * sr), Math.trunc(0.003 * sr) + 8)); }
    this.dfL = LEX_DIFF.map(v => new PAP(Math.trunc(v * 0.001 * sr), 40)); this.dfR = LEX_DIFF.map(v => new PAP(Math.trunc((v + 1.9) * 0.001 * sr), 40));
    this.raw = new PDL(Math.trunc(0.3 * sr)); this.injL = new PDL(Math.trunc(0.5 * sr)); this.injR = new PDL(Math.trunc(0.5 * sr)); this.preL = new PDL(Math.trunc(0.5 * sr)); this.preR = new PDL(Math.trunc(0.5 * sr));
    this.y = new Float64Array(8); this.lp = new Float64Array(8); this.lo = new Float64Array(8); this.rng = new Uint32Array(8); this.ph = new Float64Array(8); this.a = new Float64Array(8); this.b = new Float64Array(8);
    this.erng = new Uint32Array(4); this.eph = new Float64Array(4); this.ea = new Float64Array(4); this.eb = new Float64Array(4);
    for (let i = 0; i < 8; i++) { this.rng[i] = Math.imul(0x9E3779B9, i + 1) >>> 0; this.ph[i] = i / 8; this.a[i] = this.rnd(i); this.b[i] = this.rnd(i); }
    for (let j = 0; j < 4; j++) { this.eph[j] = 0.25 * j; this.erng[j] = Math.imul(0x85EBCA6B, j + 7) >>> 0; this.ea[j] = this.ernd(j); this.eb[j] = this.ernd(j); }
    this.oL = 0; this.oR = 0; }
  rnd(i) { this.rng[i] = pLcg(this.rng[i]); return ((this.rng[i] >>> 8) & 0xFFFF) / 32768 - 1; }
  ernd(j) { this.erng[j] = pLcg(this.erng[j]); return ((this.erng[j] >>> 8) & 0xFFFF) / 32768 - 1; }
  adv(i, hz) { this.ph[i] += hz / this.sr; if (this.ph[i] >= 1) { this.ph[i] -= 1; this.a[i] = this.b[i]; this.b[i] = this.rnd(i); } }
  eadv(j, hz) { this.eph[j] += hz / this.sr; if (this.eph[j] >= 1) { this.eph[j] -= 1; this.ea[j] = this.eb[j]; this.eb[j] = this.ernd(j); } }
  mod(i) { let t = this.ph[i]; t = t * t * (3 - 2 * t); return this.a[i] + (this.b[i] - this.a[i]) * t; }
  emod(j) { let t = this.eph[j]; t = t * t * (3 - 2 * t); return this.ea[j] + (this.eb[j] - this.ea[j]) * t; }
  process(inL, inR, p) { const sr = this.sr; this.raw.push(0.5 * (inL + inR)); this.preL.push(inL); this.preR.push(inR);
    let xl = inL, xr = inR; if (p.preDelayMs > 0) { const pd = Math.max(1, p.preDelayMs * 0.001 * sr); xl = this.preL.read(pd); xr = this.preR.read(pd); }
    const md = LEX_MODES[Math.max(0, Math.min(4, p.lexMode | 0))]; const diffE = Math.max(pcl01(p.diffusion), md[2]), sizeE = p.size * md[0], dg = 0.2 + 0.55 * diffE;
    for (let i = 0; i < 4; i++) { xl = this.dfL[i].tick(xl, dg); xr = this.dfR[i].tick(xr, dg); }
    this.injL.push(xl); this.injR.push(xr);
    const winMs = 3 + 190 * pcl01(p.spread) * pcl01(p.spread), sh = pcl01(p.shape * md[4]); let il = 0, ir = 0, wsum = 0;
    for (let k = 0; k < 8; k++) { const w = (1 - sh) * (k === 0 ? 1 : 0) + sh * (k + 1) / 36, dly = Math.max(1, winMs * 0.001 * sr * k / 7); il += w * this.injL.read(dly); ir += w * this.injR.read(dly); wsum += w; }
    il /= wsum; ir /= wsum;
    const rt60 = 0.3 + 9.7 * p.decay * p.decay, bass = Math.max(0.3, Math.min(3, p.bass)), damp = Math.exp(-2 * Math.PI * p.dampHz / sr), kx = 1 - Math.exp(-2 * Math.PI * Math.min(p.xoverHz, 0.45 * sr) / sr);
    const mv = md[1], spinHz = 0.05 + (0.7 + 0.9 * mv) * p.spin, wanderS = (0.0012 + 0.0073 * mv) * pcl01(p.wander) * sr * (0.5 + 0.5 * sizeE), apg = 0.3 + 0.3 * diffE;
    const y = this.y; let sum = 0;
    for (let i = 0; i < 8; i++) { this.adv(i, spinHz * (0.75 + 0.07 * i)); const m = this.mod(i); let len = LEX_LINES[i] * 0.001 * sr * sizeE;
      len = Math.min(len, this.dl[i].capacity() - 2 * wanderS - 8); let v = this.dl[i].read(Math.max(2, len + wanderS * m)); v = this.ap[i].tick(v, apg, -0.25 * wanderS * m);
      const lenS = (len + LEX_AP[i] * 0.001 * sr) / sr, gMid = Math.min(0.9995, Math.pow(10, -3 * lenS / rt60)), gLow = Math.min(0.9995, Math.pow(10, -3 * lenS / (rt60 * bass)));
      this.lp[i] = v * (1 - damp) + this.lp[i] * damp; this.lo[i] += kx * (this.lp[i] - this.lo[i]); y[i] = this.lo[i] * gLow + (this.lp[i] - this.lo[i]) * gMid; sum += y[i]; }
    const mixk = sum * (2 / 8); for (let i = 0; i < 8; i++) this.dl[i].push(y[i] - mixk + (i % 2 ? ir : il) * 0.5);
    let oL = 0, oR = 0; for (let i = 0; i < 8; i++) { const v = y[i] * (i & 2 ? -1 : 1); if (i % 2) oR += v; else oL += v; }
    oL *= 0.5 * LEX_LEVEL * md[5]; oR *= 0.5 * LEX_LEVEL * md[5];
    const lvl = Math.min(1, 0.9 * pcl01(p.early) * md[3]);
    for (let j = 0; j < 4; j++) { this.eadv(j, spinHz * 0.6); const d = LEX_EARLY[j] * 0.001 * sr * (0.4 + 0.6 * sizeE) + 0.0004 * sr * pcl01(p.wander) * this.emod(j); const e = this.raw.read(Math.max(2, d)) * lvl * LEX_EG[j]; if (j % 2) oR += e; else oL += e; }
    this.oL = oL; this.oR = oR; } }
class PShift { constructor(sr, winMs) { this.win = winMs * 0.001 * sr; this.buf = new PDL(Math.trunc(this.win * 2) + 16); this.phase = 0; }
  tick(x, ratio) { this.buf.push(x); this.phase += (1 - ratio) / this.win; this.phase -= Math.floor(this.phase); let p2 = this.phase + 0.5; p2 -= Math.floor(p2);
    const head = ph => { let w = Math.sin(Math.PI * ph); w *= w; return w * this.buf.read(Math.max(1, ph * this.win + 1)); }; return head(this.phase) + head(p2); } }
class ShimDelay {
  constructor(sr) { this.sr = sr; this.dl = [new PDL(Math.trunc(16.2 * sr)), new PDL(Math.trunc(16.2 * sr))]; this.rg = 1; this.rc = -1; this.ps = [new PShift(sr, 60), new PShift(sr, 60)];
    this.dif = [0, 1].map(() => [0.0051, 0.0079, 0.0113].map(v => new PAP(Math.trunc(v * sr)))); this.lp = [0, 0]; this.sm = [0, 0]; this.lfo = [0, 0]; this.revPh = 0; this.duckEnv = 0; this.duckG = 0;
    this.rng = new Uint32Array(8); this.ph = new Float64Array(8); this.a = new Float64Array(8); this.b = new Float64Array(8);
    for (let k = 0; k < 8; k++) { this.rng[k] = Math.imul(0x9E3779B9, k + 3) >>> 0; this.ph[k] = k / 8; this.a[k] = this.rnd(k); this.b[k] = this.rnd(k); } this.oL = 0; this.oR = 0; }
  // CLEAR ON (note, beat, bar...): fade the echoes out over 4 ms, then wipe everything older than the fade
  reset() { if (this.rc < 0) this.rc = Math.max(1, Math.round(0.004 * this.sr)); }
  rnd(k) { this.rng[k] = pLcg(this.rng[k]); return ((this.rng[k] >>> 8) & 0xFFFF) / 32768 - 1; }
  mod(k) { let t = this.ph[k]; t = t * t * (3 - 2 * t); return this.a[k] + (this.b[k] - this.a[k]) * t; }
  process(inL, inR, p) { const sr = this.sr, twoPi = 6.2831853;
    if (this.rc >= 0) { this.rg = Math.max(0, this.rg - 1 / (0.004 * sr)); if (--this.rc <= 0) { const K = Math.round(0.004 * sr) + 2; this.dl[0].keepRecent(K); this.dl[1].keepRecent(K); this.lp[0] = this.lp[1] = this.sm[0] = this.sm[1] = 0; this.ps[0].buf.clear(); this.ps[1].buf.clear(); this.rc = -1; this.rg = 0; } }
    else if (this.rg < 1) this.rg = Math.min(1, this.rg + 1 / (0.004 * sr)); const ratio = Math.pow(2, p.shiftSemis / 12), damp = p.hold ? 0 : Math.exp(-twoPi * p.dampHz / sr);
    const dry = [inL, inR], inn = [inL, inR], out = [0, 0], fb = [0, 0], d2 = [0, 0], dv = [0, 0], mt = [0, 0];
    const tape = p.type === 1, pong = p.type === 2, chor = p.type === 3, rev = p.type === 4;
    if (pong) { const m = 0.5 * (inL + inR); inn[0] = m; inn[1] = 0; } if (p.hold) { inn[0] = 0; inn[1] = 0; }
    const xf = pong ? 1 : p.crossFb, feedback = p.hold ? 1 : p.feedback; let dg = 1;
    { const a = Math.max(Math.abs(inL), Math.abs(inR)); this.duckEnv += (a > this.duckEnv ? 1 - Math.exp(-1 / (0.002 * sr)) : 1 - Math.exp(-1 / (0.12 * sr))) * (a - this.duckEnv);
      if (p.duck > 0.0005) { const thr = 0.01 + 0.4 * p.duckThr * p.duckThr, open = this.duckEnv > thr ? 1 : 0; this.duckG += (open > this.duckG ? 1 - Math.exp(-1 / (0.01 * sr)) : 1 - Math.exp(-1 / (0.25 * sr))) * (open - this.duckG); dg = Math.pow(10, -18 * Math.min(1, p.duck) * this.duckG / 20); } else this.duckG = 0; }
    if (tape || chor) { this.lfo[0] += (tape ? 0.6 * p.modRate : p.modRate) / sr; this.lfo[1] += 6.5 / sr; for (let i = 0; i < 2; i++) this.lfo[i] -= Math.floor(this.lfo[i]);
      for (let c = 0; c < 2; c++) { if (tape) { const depth = 0.3 + 0.7 * p.modDepth; mt[c] = (Math.sin(twoPi * this.lfo[0]) * 0.0012 + Math.sin(twoPi * (this.lfo[1] + 0.3 * c)) * 0.00025) * sr * depth; } else mt[c] = Math.sin(twoPi * (this.lfo[0] + 0.25 * c)) * p.modDepth * 0.006 * sr; } }
    const smearEff = tape ? Math.max(p.smear, 0.3) : p.smear, ks = 1 - Math.exp(-twoPi * (14000 * (1 - smearEff) + 1800 * smearEff) / sr), nv = Math.max(1, Math.min(8, p.voices)), wanderS = p.wander * 0.006 * sr, spinHz = 0.05 + 1.2 * p.spin;
    if (nv > 1 || p.wander > 0) for (let k = 0; k < 8; k++) { this.ph[k] += spinHz * (0.8 + 0.06 * k) / sr; if (this.ph[k] >= 1) { this.ph[k] -= 1; this.a[k] = this.b[k]; this.b[k] = this.rnd(k); } }
    const maxD = this.dl[0].capacity() - 4, base0 = Math.min(maxD, Math.max(2, p.timeMs * 0.001 * sr));
    if (rev) { this.revPh += 2 / base0; this.revPh -= Math.floor(this.revPh); }
    for (let c = 0; c < 2; c++) { const base = Math.min(maxD, Math.max(2, p.timeMs * 0.001 * sr * (c ? 1 + p.wide : 1))), t = Math.min(maxD, Math.max(2, base + mt[c] + 0.25 * wanderS * this.mod(c))); let d;
      if (rev) { const h1 = this.revPh, h2 = this.revPh + 0.5 - Math.floor(this.revPh + 0.5), w1 = Math.sin(Math.PI * h1), w2 = Math.sin(Math.PI * h2);
        d = w1 * w1 * this.dl[c].read(Math.min(maxD, Math.max(2, base * h1 + 2))) + w2 * w2 * this.dl[c].read(Math.min(maxD, Math.max(2, base * h2 + 2))); } else d = this.dl[c].read(t);
      this.lp[c] = d * (1 - damp) + this.lp[c] * damp; if (smearEff > 0.001) { this.sm[c] += ks * (this.lp[c] - this.sm[c]); this.lp[c] = this.sm[c]; }
      const shifted = this.ps[c].tick(this.lp[c], ratio); fb[c] = (this.lp[c] * (1 - p.shimmerAmount) + shifted * p.shimmerAmount) * feedback * this.rg;
      if (p.tap2 > 0) d2[c] = p.tap2 * this.dl[c].read(Math.min(maxD, Math.max(2, base * p.tap2Ratio)));
      if (nv > 1) { let sum = 0, wsq = 0; for (let k = 1; k < nv; k++) { const w = Math.exp(p.slope * 1.5 * (k / nv - 0.5) * 2); sum += w * this.dl[c].read(Math.min(maxD, Math.max(2, base * k / nv + wanderS * this.mod((k * 2 + c) % 8)))); wsq += w * w; } dv[c] = 0.7 * sum / Math.sqrt(Math.max(1e-6, wsq)); } }
    const ax = Math.min(1, Math.abs(xf));
    for (let c = 0; c < 2; c++) { let x = inn[c]; if (p.diffusion > 0) { const g = 0.15 + 0.5 * p.diffusion; for (const a of this.dif[c]) x = a.tick(x, g); }
      this.dl[c].push(x + Math.tanh(fb[c] * (1 - ax) + fb[1 - c] * xf)); out[c] = dry[c] * (1 - p.mix) + (this.lp[c] + d2[c] + dv[c]) * p.mix * dg * p.level * this.rg; }
    this.oL = out[0]; this.oR = out[1]; } }
class ReverbUnit {
  constructor(sr) { this.sr = sr; this.plate = new PlateRev(sr); this.hall = new HallRev(sr); this.velvet = new VelvetRev(sr); this.lex = new LexRev(sr); this.ps = [new PShift(sr, 80), new PShift(sr, 80)]; this.qs = [new PShift(sr, 80), new PShift(sr, 80)]; this.pp = {}; this.last = [0, 0]; this.f = new Float64Array(4); this.oL = 0; this.oR = 0; }
  process(inL, inR, s) { const shim = s.shimmer && (s.shimmerAmount > 0 || s.shimmer2Amount > 0), ratio = Math.pow(2, s.shimmerSemis / 12); let fl = inL, fr = inR;
    if (shim) { let g = 0.4 * Math.min(1, Math.max(0, s.shimmerAmount)) * s.shGain, g2 = 0.4 * Math.min(1, Math.max(0, s.shimmer2Amount)) * s.shGain; if (g + g2 > 0.4) { const k = 0.4 / (g + g2); g *= k; g2 *= k; }
      if (s.type === 0 && s.lexBlend < 0.5) { const dk = Math.min(1, Math.max(0.25, (1 - s.p.decay) / 0.1)); g *= dk; g2 *= dk; }
      fl += g * this.ps[0].tick(this.last[0], ratio); fr += g * this.ps[1].tick(this.last[1], ratio);
      if (s.shimmer2Amount > 0) { const r2 = Math.pow(2, s.shimmer2Semis / 12); fl += g2 * this.qs[0].tick(this.last[0], r2); fr += g2 * this.qs[1].tick(this.last[1], r2); } }
    const bl = Math.min(1, Math.max(0, s.lexBlend)); let wl = 0, wr = 0, xl = 0, xr = 0;
    if (bl < 0.999) { const pp = Object.assign(this.pp, s.p);
      switch (s.type) {
        case 0: this.plate.process(fl, fr, s.p); wl = this.plate.oL; wr = this.plate.oR; break;
        case 2: this.velvet.process(fl, fr, s.p); wl = this.velvet.oL; wr = this.velvet.oR; break;
        case 3: pp.size = s.p.size * 0.28; pp.decay = s.p.decay * 0.6; pp.modDepth = s.p.modDepth * 0.4; this.hall.process(fl, fr, pp); wl = this.hall.oL * 0.89; wr = this.hall.oR * 0.89; break;
        case 4: pp.size = s.p.size * 0.55; pp.decay = s.p.decay * 0.85; pp.dampHz = s.p.dampHz * 0.9; this.hall.process(fl, fr, pp); wl = this.hall.oL * 0.94; wr = this.hall.oR * 0.94; break;
        case 5: pp.size = s.p.size * 1.6; pp.decay = 0.35 + 0.65 * s.p.decay; pp.dampHz = s.p.dampHz * 0.55; this.hall.process(fl, fr, pp); wl = this.hall.oL * 1.3; wr = this.hall.oR * 1.3; break;
        default: this.hall.process(fl, fr, s.p); wl = this.hall.oL; wr = this.hall.oR; } }
    wl *= s.spGain; wr *= s.spGain;
    if (bl > 0.001) { this.lex.process(fl, fr, s.p); xl = this.lex.oL * s.lxGain; xr = this.lex.oR * s.lxGain; }
    const fbl = wl * (1 - bl) + xl * bl * (1 / LEX_LEVEL), fbr = wr * (1 - bl) + xr * bl * (1 / LEX_LEVEL);
    wl = wl * (1 - bl) + xl * bl; wr = wr * (1 - bl) + xr * bl; this.last[0] = Math.tanh(fbl); this.last[1] = Math.tanh(fbr);
    if (s.wetHpHz > 20.5 || s.wetLpHz < 19999) { const sr = this.sr, kh = 1 - Math.exp(-6.2831853 * Math.min(s.wetHpHz, 0.45 * sr) / sr), kl = 1 - Math.exp(-6.2831853 * Math.min(s.wetLpHz, 0.45 * sr) / sr), w = [wl, wr];
      for (let c = 0; c < 2; c++) { this.f[c * 2] += kl * (w[c] - this.f[c * 2]); w[c] = this.f[c * 2]; this.f[c * 2 + 1] += kh * (w[c] - this.f[c * 2 + 1]); w[c] -= this.f[c * 2 + 1]; } wl = w[0]; wr = w[1]; }
    this.oL = inL * (1 - s.mix) + wl * s.mix * s.level; this.oR = inR * (1 - s.mix) + wr * s.mix * s.level; } }

// ---------- FX rack: Drive trio, EQ, chorus, delay, reverb (Purrrverb engines), OTT, Dance Master 2, lookahead limiter ----------
// Everything is off by default (old sounds unchanged). Order: drive, eq, chorus, delay, reverb, ott, dance master 2, limiter.
// Reverb and delay engines are JS ports of Purrrverb (src/Reverb.h); drive trio is ported from PurrOne.
const FX_DIVS = [0.25, 0.5, 0.75, 1, 1.5, 2, 4, 8, 16];             // delay time in beats: 1/16, 1/8, 1/8., 1/4, 1/4., 1/2, 1 bar, 2 bars, 4 bars
const FX_RST = [0, 0, 1, 4, 8, 16];                                  // CLEAR ON: off, note, beat, bar, 2 bars, 4 bars (grid length in beats)
const EQ_N = 8, EQ_F0 = [30, 120, 300, 700, 1500, 3500, 8000, 16000];
const EQ_KEYS = []; for (let n = 1; n <= EQ_N; n++) EQ_KEYS.push({ on: 'e' + n + 'on', ty: 'e' + n + 'ty', f: 'e' + n + 'f', g: 'e' + n + 'g', q: 'e' + n + 'q', dy: 'e' + n + 'dy', th: 'e' + n + 'th', dg: 'e' + n + 'dg', sa: 'e' + n + 'sa', am: 'e' + n + 'am' });
const FX_DEF = { drive:0, trans:0, fuzz:0, drvMix:1,
  choMix:0, choRate:0.35, choDepth:0.5,
  dlyMix:0, dlyDiv:1, dlyFb:0.35, dlyTone:0.6, dlyType:2, dlyShift:0, dlyShim:0, dlyWide:0, dlyDuck:0, dlyMod:0, dlySync:0, dlyMs:400, dlyRst:0,
  revMix:0, revType:1, revSize:1, revDecay:0.6, revDamp:6000, revPre:10, revMod:0.5, revColor:0, revShift:12, revShim:0, revShift2:7, revShim2:0, revHp:20, revLp:20000, revLevel:1,
  lexMix:0, lexMode:0, lexBass:1, lexXover:500, lexShape:0.5, lexSpread:0.5, lexDiff:0.7, lexSpin:0.5, lexWander:0.5, lexEarly:0.5,
  opMode:0, opPr:22, opGn:50, opMix:0,
  ottAmt:0, dmMix:0, dmAmt:0.5, dmB1:1, dmB2:1, dmB3:1, dmB4:1, dmOut:0 };
for (let n = 0; n < EQ_N; n++) { const k = EQ_KEYS[n]; FX_DEF[k.on] = 0; FX_DEF[k.ty] = 0; FX_DEF[k.f] = EQ_F0[n]; FX_DEF[k.g] = 0; FX_DEF[k.q] = 1; FX_DEF[k.dy] = 0; FX_DEF[k.th] = -24; FX_DEF[k.dg] = -6; FX_DEF[k.sa] = 0; FX_DEF[k.am] = 0.3; }
const FX_KEYS = Object.keys(FX_DEF);
const FX_INT = { dlyDiv:1, dlyType:1, dlySync:1, dlyRst:1, revType:1, lexMode:1, opMode:1 };
for (const k of EQ_KEYS) { FX_INT[k.on] = 1; FX_INT[k.ty] = 1; FX_INT[k.dy] = 1; FX_INT[k.sa] = 1; }
const PI_ = Math.PI;
const pSstep = t => { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); };
const pAsym = (u, nl) => u >= 0 ? Math.tanh(u) : nl * Math.tanh(u / nl);
function purrShaper(x, drive, xs, fuzz) {            // PurrOne colour stack: Drive (tanh), Transistor (asymmetric), Fuzz (lopsided + growl)
  const dn = pSstep((drive - 0.8) * 5), xn = pSstep((xs - 0.8) * 5), fn = pSstep((fuzz - 0.8) * 5); let y = x;
  if (drive > 0.001) { y = Math.tanh(x * (1 + drive * 5 + dn * 30)); if (dn > 0) y += dn * (Math.tanh(y * (2 + 10 * dn)) - y); }
  if (xs > 0.001) { const nl = Math.max(0.25, 1 - 0.3 * xs - 0.25 * xn), u = y * (1 + xs * 5 + xn * 30); y = pAsym(u, nl); y += (0.3 * xs + 0.25 * xn) * y * y; if (xn > 0) { const y2 = pAsym(y * (2 + 10 * xn) + 0.15 * xn, nl); y += xn * (y2 - y); } }
  if (fuzz > 0.001) { const fz = 1 + fuzz * 14 + fn * 70, bf = 0.5 * Math.min(1, fuzz); y = Math.tanh(y * fz + bf) - Math.tanh(bf); if (fn > 0) { const r = Math.sqrt(y * y + 0.02) - 0.1414; y += fn * 0.7 * (r - 0.3); y = Math.tanh(y * (1 + 0.8 * fn)); } }
  return y;
}
function purrMakeup(drive, xs, fuzz, ref) { let a = 0, b = 0; for (let i = 0; i < 64; i++) { const x = ref * Math.sin(2 * PI_ * i / 64); const y1 = purrShaper(x, drive, xs, fuzz); a += x * x; b += y1 * y1; } const m = b > 1e-9 ? Math.sqrt(a / b) : 1; return Math.min(4, Math.max(0.25, m)); }
// 2x oversampler (31 tap halfband, 15 samples of latency at the base rate), streaming
const OS_H = (() => { const n = 31, m = 15, h = new Float64Array(n), i0 = x => { let s = 1, t = 1; for (let k = 1; k < 30; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
  let sum = 0; for (let i = 0; i < n; i++) { const k = i - m, r = 2 * i / (n - 1) - 1, w = i0(7 * Math.sqrt(1 - r * r)) / i0(7); h[i] = (k === 0 ? 0.5 : Math.sin(PI_ * k / 2) / (PI_ * k)) * w; sum += h[i]; } for (let i = 0; i < n; i++) h[i] /= sum; return h; })();
const OS_LAT = 15;
class OS2 { constructor() { this.x = new Float64Array(64); this.z = new Float64Array(64); this.xp = 0; this.zp = 0; }
  up(v) { this.xp = (this.xp + 1) & 63; this.x[this.xp] = v; const o = [0, 0];
    for (let t = 0; t < 31; t += 2) o[0] += OS_H[t] * this.x[(this.xp - (t >> 1)) & 63];
    for (let t = 1; t < 31; t += 2) o[1] += OS_H[t] * this.x[(this.xp - ((t - 1) >> 1)) & 63];
    o[0] *= 2; o[1] *= 2; return o; }
  down(a, b) { this.zp = (this.zp + 1) & 63; this.z[this.zp] = a; this.zp = (this.zp + 1) & 63; this.z[this.zp] = b; let s = 0; for (let t = 0; t < 31; t++) s += OS_H[t] * this.z[(this.zp - 1 - t) & 63]; return s; } }
function rbj(type, f, q, g, sr) {          // returns [b0,b1,b2,a1,a2] normalised
  const w = 2 * PI_ * Math.min(f, 0.45 * sr) / sr, c = Math.cos(w), s = Math.sin(w); let b0, b1, b2, a0, a1, a2;
  if (type === 'hp') { const al = s / (2 * q); b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; }
  else if (type === 'lp') { const al = s / (2 * q); b0 = (1 - c) / 2; b1 = 1 - c; b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; }
  else if (type === 'nt') { const al = s / (2 * q); b0 = 1; b1 = -2 * c; b2 = 1; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; }
  else if (type === 'bp') { const al = s / (2 * q); b0 = al; b1 = 0; b2 = -al; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; }
  else if (type === 'pk') { const A = Math.pow(10, g / 40), al = s / (2 * q); b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; }
  else { const A = Math.pow(10, g / 40), al = s / 2 * Math.SQRT2, t = 2 * Math.sqrt(A) * al;
    if (type === 'ls') { b0 = A * ((A + 1) - (A - 1) * c + t); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - t); a0 = (A + 1) + (A - 1) * c + t; a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - t; }
    else { b0 = A * ((A + 1) + (A - 1) * c + t); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - t); a0 = (A + 1) - (A - 1) * c + t; a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - t; } }
  return [b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0];
}
// EQ: 8 bands, each PEAK, LOW SHELF, HIGH SHELF, HPF, LPF, NOTCH or FORMANT (two peaks, the second at 2.3x the frequency and 0.6x the gain; our own recipe).
// Per band: optional dynamic gain (gain moves from G to DG as the band's own level passes THR) and optional saturation (ADAA, band-passed).
function eqCoefs(type, f, q, g, sr) {
  q = Math.max(0.2, q);
  switch (type) {
    case 1: return [rbj('ls', f, 1, g, sr)];
    case 2: return [rbj('hs', f, 1, g, sr)];
    case 3: return [rbj('hp', f, q, 0, sr)];
    case 4: return [rbj('lp', f, q, 0, sr)];
    case 5: return [rbj('nt', f, q, 0, sr)];
    case 6: return [rbj('pk', f, q, g, sr), rbj('pk', Math.min(f * 2.3, 0.45 * sr), q * 1.4, g * 0.6, sr)];
    default: return [rbj('pk', f, q, g, sr)];
  }
}
function eqSecDb(secs, f, sr) {      // magnitude in dB of a list of biquad sections at f Hz
  const w = 2 * PI_ * f / sr, c1 = Math.cos(w), s1 = Math.sin(w), c2 = Math.cos(2 * w), s2 = Math.sin(2 * w); let db = 0;
  for (const k of secs) { const nr = k[0] + k[1] * c1 + k[2] * c2, ni = -(k[1] * s1 + k[2] * s2), dr = 1 + k[3] * c1 + k[4] * c2, di = -(k[3] * s1 + k[4] * s2); db += 10 * Math.log10((nr * nr + ni * ni) / (dr * dr + di * di) + 1e-30); }
  return db;
}
function eqBandDb(S, n, f, sr, useDyn) {   // one band's response (static gain, or the dynamic gain when useDyn)
  const k = EQ_KEYS[n]; return eqSecDb(eqCoefs(S[k.ty] | 0, S[k.f], S[k.q], useDyn ? S[k.dg] : S[k.g], sr), f, sr);
}
function eqResponseDb(S, f, sr) {    // total static response in dB at f Hz (for the display)
  let db = 0; for (let n = 0; n < EQ_N; n++) if (S[EQ_KEYS[n].on] > 0.5) db += eqBandDb(S, n, f, sr, false); return db;
}
const lnc = x => { const a = Math.abs(x); return a + Math.log1p(Math.exp(-2 * a)) - 0.6931471805599453; };
// band saturators: [function, antiderivative] for ADAA; index = type (0 clean, 1 warm, 2 tube, 3 transistor, 4 distortion, 5 saturation, 6 fat cat)
const EQ_SAT = [null,
  [x => Math.tanh(0.7 * x) / 0.7, x => lnc(0.7 * x) / 0.49],
  [x => Math.tanh(x + 0.3) - Math.tanh(0.3), x => lnc(x + 0.3) - Math.tanh(0.3) * x],
  [x => x / (1 + Math.abs(x)), x => Math.abs(x) - Math.log1p(Math.abs(x))],
  [x => x > 1 ? 1 : x < -1 ? -1 : x, x => { const a = Math.abs(x); return a <= 1 ? 0.5 * x * x : a - 0.5; }],
  [x => { const a = Math.abs(x); return a >= 1 ? (x > 0 ? 1 : -1) : 1.5 * x - 0.5 * x * x * x; }, x => { const a = Math.abs(x); return a <= 1 ? 0.75 * x * x - 0.125 * x * x * x * x : a - 0.375; }],
  [x => { const t = Math.tanh(x); return t + 0.18 * t * t; }, x => lnc(x) + 0.18 * (x - Math.tanh(x))]];
function bqz(k, x, Z, o) { const y = k[0] * x + Z[o]; Z[o] = k[1] * x - k[3] * y + Z[o + 1]; Z[o + 1] = k[2] * x - k[4] * y; return y; }
const DM_F = [113, 1374, 8152], DM_RATIO = [4.74, 4.6, 2.83, 5.75], DM_ATT = [0.5, 40, 15.2, 10.7], DM_REL = [3.09, 120, 90, 38.86];
class PawFx {
  constructor(sr) {
    this.sr = sr; const z = n => new Float32Array(n);
    this.sm = {}; for (const key of FX_KEYS) this.sm[key] = FX_DEF[key];
    // drive trio (2x oversampled, dry path delayed by the oversampler latency so the latency never changes)
    this.os = [new OS2(), new OS2()]; this.drDry = [new Float64Array(32), new Float64Array(32)]; this.drP = 0; this.drDc = [0, 0]; this.mkKey = ''; this.mk = 1;
    // eq
    this.eqZ = new Float64Array(EQ_N * 8); this.eqD = new Float64Array(EQ_N * 4); this.eqS = new Float64Array(EQ_N * 4); this.eqXp = new Float64Array(EQ_N * 2); this.eqDc = new Float64Array(EQ_N * 2); this.eqPi = new Float64Array(EQ_N * 2); this.eqPo = new Float64Array(EQ_N * 2); this.eqMg = new Float64Array(EQ_N * 2).fill(1);
    this.eqEnv = new Float64Array(EQ_N); this.eqKd = new Float64Array(EQ_N); this.eqDyn = new Float64Array(EQ_N);
    // opto leveller (LA-2A style, our own model)
    this.op = { env: 0, gf: 0, gs: 0, gr: 0 }; this.opGR = 0;
    // chorus
    this.choN = Math.ceil(0.05 * sr); this.choL = z(this.choN); this.choR = z(this.choN); this.choW = 0; this.choPh = 0;
    // purrrverb engines (created when first needed)
    this.dly = null; this.rev = null; this.dTms = 0; this.dlyP = { timeMs: 450, feedback: 0.35, shiftSemis: 0, dampHz: 5000, mix: 0.5, shimmerAmount: 0, crossFb: 0, wide: 0, tap2: 0, tap2Ratio: 0.5, voices: 1, slope: 0, wander: 0, spin: 0.5, diffusion: 0, type: 2, hold: false, duck: 0, duckThr: 0.3, smear: 0, modDepth: 0, modRate: 0.8, level: 1 };
    this.revP = { decay: 0.6, dampHz: 6000, preDelayMs: 0, size: 1, modDepth: 0.5, color: 0, special: 0.5, bass: 1, xoverHz: 500, shape: 0.5, spread: 0.5, diffusion: 0.7, spin: 0.5, wander: 0.5, early: 0.5, lexMode: 0 };
    this.revS = { type: 1, p: this.revP, shimmerSemis: 12, shimmerAmount: 0, shimmer2Semis: 7, shimmer2Amount: 0, wetHpHz: 20, wetLpHz: 20000, shimmer: true, spGain: 1, shGain: 1, lxGain: 1, lexBlend: 0, mix: 0, level: 1 };
    this.dHold = 0; this.rTail = 0; this.beat = 0; this.noteRst = false;   // beat: song position in beats (the plugin sets it from the host)
    // OTT and Dance Master 2
    this.ott = null; this.ottInit(); this.dmInit();
    // limiter
    this.la = Math.max(8, Math.round(0.0015 * sr)); this.limL = z(this.la); this.limR = z(this.la); this.limG = new Float32Array(this.la).fill(1);
    this.limMin = new Float32Array(this.la).fill(1); this.limPos = 0; this.limSum = this.la; this.limOut = 1;
    this.relC = 1 - Math.exp(-1 / (0.08 * sr));
    this.lat = this.la + OS_LAT; this.dmGR = [0, 0, 0, 0]; this.limGR = 0;
  }
  // 4th order Linkwitz-Riley (two cascaded Butterworth biquads), low and high
  static lr(f, sr, high) {
    const w = 2 * Math.PI * f / sr, c = Math.cos(w), s = Math.sin(w), a = s / Math.SQRT2;
    const a0 = 1 + a, b = high ? [(1 + c) / 2, -(1 + c), (1 + c) / 2] : [(1 - c) / 2, 1 - c, (1 - c) / 2];
    return { b0: b[0] / a0, b1: b[1] / a0, b2: b[2] / a0, a1: -2 * c / a0, a2: (1 - a) / a0, z: [[0, 0], [0, 0], [0, 0], [0, 0]] };
  }
  static bq(f, x, ch, st) { const z = f.z[ch * 2 + st]; const y = f.b0 * x + z[0]; z[0] = f.b1 * x - f.a1 * y + z[1]; z[1] = f.b2 * x - f.a2 * y; return y; }
  ottInit() {
    const sr = this.sr, mk = (f, h) => ({ f1: PawFx.lr(f, sr, h), f2: PawFx.lr(f, sr, h) });
    this.ott = { lo1: mk(130, false), hi1: mk(130, true), lo2: mk(2800, false), hi2: mk(2800, true), apLo: mk(2800, false), apHi: mk(2800, true),
      env: [0, 0, 0], gain: [0, 0, 0], aA: 1 - Math.exp(-1 / (0.002 * sr)), aR: [0.15, 0.09, 0.06].map(t => 1 - Math.exp(-1 / (t * sr))) };
  }
  dmInit() {
    const sr = this.sr, mk = (f, h) => ({ f1: PawFx.lr(f, sr, h), f2: PawFx.lr(f, sr, h) });
    this.dm = { l1: mk(DM_F[0], false), h1: mk(DM_F[0], true), l2: mk(DM_F[1], false), h2: mk(DM_F[1], true), l3: mk(DM_F[2], false), h3: mk(DM_F[2], true),
      a2l: mk(DM_F[1], false), a2h: mk(DM_F[1], true), a3l: mk(DM_F[2], false), a3h: mk(DM_F[2], true), a3l_b: mk(DM_F[2], false), a3h_b: mk(DM_F[2], true),
      env: [0, 0, 0, 0], gr: [0, 0, 0, 0], aA: DM_ATT.map(t => Math.exp(-1 / (0.001 * t * sr))), aR: DM_REL.map(t => Math.exp(-1 / (0.001 * t * sr))) };
  }
  run(inL, inR, m, P, S) {          // processes m samples in place; reads FX_KEYS from S (smoothed here) and bpm from P
    const sr = this.sr, sm = 1 - Math.exp(-m / (0.012 * sr)), sk = this.sm, B = PawFx.bq;
    for (const key of FX_KEYS) sk[key] = FX_INT[key] ? S[key] : sk[key] + (S[key] - sk[key]) * sm;
    const drive = sk.drive, trans = sk.trans, fuzz = sk.fuzz, drvMix = sk.drvMix, choMix = sk.choMix, dlyMix = sk.dlyMix, revMix = sk.revMix, ott = sk.ottAmt, dmMix = sk.dmMix;
    // --- coefficients per block ---
    const drOn = drive + trans + fuzz > 0.001;
    let mk = 1; if (drOn) { const key = drive.toFixed(3) + trans.toFixed(3) + fuzz.toFixed(3); if (key !== this.mkKey) { this.mkKey = key; this.mk = purrMakeup(drive, trans, fuzz, 0.5); } mk = this.mk; }
    const eqAA = 1 - Math.exp(-1 / (0.004 * sr)), eqAR = 1 - Math.exp(-1 / (0.06 * sr)), eqDcK = 1 - Math.exp(-6.2831853 * 15 / sr), eqPk = 1 - Math.exp(-1 / (0.25 * sr)), eqGk = 1 - Math.exp(-1 / (0.1 * sr)), eqAct = [];
    for (let n = 0; n < EQ_N; n++) { const k = EQ_KEYS[n]; if (!(sk[k.on] > 0.5)) { this.eqKd[n] = 0; this.eqDyn[n] = 0; continue; }
      const ty = sk[k.ty] | 0, f = Math.min(Math.max(sk[k.f], 10), 0.45 * sr), q = sk[k.q];
      const dynOk = sk[k.dy] > 0.5 && (ty === 0 || ty === 1 || ty === 2 || ty === 6), g0 = sk[k.g], geff = dynOk ? g0 + (sk[k.dg] - g0) * this.eqKd[n] : g0;
      const satOn = (sk[k.sa] | 0) > 0 && sk[k.am] > 0.001 && ty !== 3 && ty !== 4, needF = ty >= 3 && ty <= 5 || Math.abs(geff) > 0.02 || dynOk;
      eqAct.push({ n, secs: needF ? eqCoefs(ty, f, q, geff, sr) : null, det: dynOk ? rbj('bp', f, Math.max(0.7, q), 0, sr) : null, thr: sk[k.th],
        sat: satOn ? EQ_SAT[sk[k.sa] | 0] : null, bps: satOn ? rbj('bp', f, ty === 1 || ty === 2 ? 0.5 : Math.min(8, Math.max(0.5, q)), 0, sr) : null, d: 1 + 8 * sk[k.am], am: sk[k.am] });
    }
    const opOn = sk.opMix > 0.001, OP = this.op, opThr = -(4 + sk.opPr * 0.4), opRatio = sk.opMode === 1 ? 10 : 3, opKnee = sk.opMode === 1 ? 8 : 12, opGainDb = (sk.opGn - 50) / 50 * 15, opMix = sk.opMix;
    const opAA = 1 - Math.exp(-1 / (0.002 * sr)), opAR = 1 - Math.exp(-1 / (0.04 * sr)), opFA = 1 - Math.exp(-1 / (0.008 * sr)), opFR = 1 - Math.exp(-1 / (0.09 * sr)), opSA = 1 - Math.exp(-1 / (0.035 * sr)), opSR = 1 - Math.exp(-1 / (1.6 * sr));
    const choHz = 0.1 * Math.pow(30, sk.choRate), choInc = choHz / sr, choDepth = (0.0008 + 0.0038 * sk.choDepth) * sr, choBase = 0.0115 * sr, choOn = choMix > 0.001;
    const beats = FX_DIVS[Math.min(8, Math.max(0, Math.round(sk.dlyDiv)))], dTarget = sk.dlySync === 1 ? Math.min(16000, Math.max(1, sk.dlyMs)) : Math.min(16.0, beats * 60 / P.bpm) * 1000;
    const rstM = Math.min(5, Math.max(0, Math.round(sk.dlyRst))), gl = FX_RST[rstM], bInc = P.bpm / 60 / sr;
    const dlOn = dlyMix > 0.001 || this.dHold > 0, dp = this.dlyP;
    if (dlOn && !this.dly) { this.dly = new ShimDelay(sr); this.dTms = dTarget; }
    dp.feedback = 0.9 * sk.dlyFb; dp.dampHz = 1500 * Math.pow(8, sk.dlyTone); dp.mix = dlyMix; dp.type = sk.dlyType; dp.shiftSemis = sk.dlyShift; dp.shimmerAmount = sk.dlyShim; dp.wide = 0.5 * sk.dlyWide; dp.duck = sk.dlyDuck; dp.modDepth = sk.dlyMod;
    const rvOn = revMix > 0.001 || this.rTail > 0, rp = this.revP, rs = this.revS;
    if (rvOn && !this.rev) this.rev = new ReverbUnit(sr);
    rs.type = sk.revType; rs.mix = revMix; rs.level = sk.revLevel; rs.shimmerSemis = sk.revShift; rs.shimmerAmount = sk.revShim; rs.shimmer2Semis = sk.revShift2; rs.shimmer2Amount = sk.revShim2; rs.wetHpHz = sk.revHp; rs.wetLpHz = sk.revLp; rs.lexBlend = sk.lexMix;
    rp.decay = sk.revDecay; rp.dampHz = sk.revDamp; rp.preDelayMs = sk.revPre; rp.size = sk.revSize; rp.modDepth = sk.revMod; rp.color = sk.revColor;
    rp.bass = sk.lexBass; rp.xoverHz = sk.lexXover; rp.shape = sk.lexShape; rp.spread = sk.lexSpread; rp.diffusion = sk.lexDiff; rp.spin = sk.lexSpin; rp.wander = sk.lexWander; rp.early = sk.lexEarly; rp.lexMode = sk.lexMode;
    this.rTail = revMix > 0.001 ? sr * 8 : Math.max(0, this.rTail - m);
    const O = this.ott, otOn = ott > 0.001;
    const D = this.dm, dmOn = dmMix > 0.001, dmTh = -8 - 24 * sk.dmAmt, dmAmtB = [sk.dmB1, sk.dmB2, sk.dmB3, sk.dmB4], dmOutG = Math.pow(10, sk.dmOut / 20);
    for (let i = 0; i < m; i++) {
      let l = inL[i], r = inR[i];
      // --- drive trio: Drive, Transistor, Fuzz (PurrOne stack, 2x oversampled, level matched); dry path aligned ---
      { const p = this.drP, dl = this.drDry[0][(p - OS_LAT) & 31], dr = this.drDry[1][(p - OS_LAT) & 31]; this.drDry[0][p & 31] = l; this.drDry[1][p & 31] = r; this.drP = p + 1;
        if (drOn) {
          const sh = (ch, v) => { const u = this.os[ch].up(v), a = purrShaper(u[0] * 1.5, drive, trans, fuzz) * mk / 1.5, b = purrShaper(u[1] * 1.5, drive, trans, fuzz) * mk / 1.5; return this.os[ch].down(a, b); };
          let wl = sh(0, l), wr = sh(1, r); this.drDc[0] += 0.0005 * (wl - this.drDc[0]); this.drDc[1] += 0.0005 * (wr - this.drDc[1]); wl -= this.drDc[0]; wr -= this.drDc[1];
          l = dl * (1 - drvMix) + wl * drvMix; r = dr * (1 - drvMix) + wr * drvMix;
        } else { this.os[0].up(0); this.os[1].up(0); l = dl; r = dr; } }
      // --- eq: 8 bands (peak, shelves, HPF, LPF, notch, formant), each with optional dynamic gain and saturation ---
      for (let e = 0; e < eqAct.length; e++) { const a = eqAct[e], n = a.n;
        if (a.det) { const pl = bqz(a.det, l, this.eqD, n * 4), pr = bqz(a.det, r, this.eqD, n * 4 + 2), pk = Math.max(Math.abs(pl), Math.abs(pr)), ev = this.eqEnv[n]; this.eqEnv[n] = ev + (pk - ev) * (pk > ev ? eqAA : eqAR); }
        if (a.secs) for (let t = 0; t < a.secs.length; t++) { const k = a.secs[t], o = (n * 2 + t) * 4; l = bqz(k, l, this.eqZ, o); r = bqz(k, r, this.eqZ, o + 2); }
        if (a.sat) { const F = a.sat[0], A = a.sat[1];
          for (let ch = 0; ch < 2; ch++) { const v = ch ? r : l, bp = bqz(a.bps, v, this.eqS, n * 4 + ch * 2), x = bp * a.d, xp = this.eqXp[n * 2 + ch], dx = x - xp; this.eqXp[n * 2 + ch] = x;
            const y = Math.abs(dx) > 1e-5 ? (A(x) - A(xp)) / dx : F(0.5 * (x + xp)), ys = y / a.d, k2 = n * 2 + ch;
            // closed-loop level match of the saturated band (250 ms power, 100 ms glide), so more drive adds harmonics, not a quieter band
            this.eqPi[k2] += eqPk * (bp * bp - this.eqPi[k2]); this.eqPo[k2] += eqPk * (ys * ys - this.eqPo[k2]);
            const gt = this.eqPo[k2] > 1e-12 ? Math.min(4, Math.max(0.5, Math.sqrt(this.eqPi[k2] / this.eqPo[k2]))) : 1; this.eqMg[k2] += eqGk * (gt - this.eqMg[k2]);
            let ex = a.am * (this.eqMg[k2] * ys - bp);
            this.eqDc[n * 2 + ch] += eqDcK * (ex - this.eqDc[n * 2 + ch]); ex -= this.eqDc[n * 2 + ch]; if (ch) r += ex; else l += ex; } }
      }
      // --- opto leveller (LA-2A style): program dependent two stage release, soft saturation, parallel mix ---
      if (opOn) {
        const pk = Math.max(Math.abs(l), Math.abs(r)); OP.env += (pk - OP.env) * (pk > OP.env ? opAA : opAR);
        const over = 20 * Math.log10(OP.env + 1e-9) - opThr; let t = 0;
        if (over > opKnee / 2) t = over * (1 - 1 / opRatio); else if (over > -opKnee / 2) { const u = over + opKnee / 2; t = u * u / (2 * opKnee) * (1 - 1 / opRatio); }
        OP.gf += (t - OP.gf) * (t > OP.gf ? opFA : opFR); OP.gs += (t - OP.gs) * (t > OP.gs ? opSA : opSR);
        const gr = 0.55 * OP.gf + 0.45 * OP.gs; OP.gr = gr; const gl = Math.pow(10, (opGainDb - gr) / 20);
        l += (Math.tanh(1.2 * l * gl) / 1.2 - l) * opMix; r += (Math.tanh(1.2 * r * gl) / 1.2 - r) * opMix;
      }
      // --- chorus ---
      if (choOn) {
        this.choL[this.choW] = l; this.choR[this.choW] = r;
        this.choPh += choInc; if (this.choPh >= 1) this.choPh -= 1;
        const rd = (buf, ph) => { const d = choBase + choDepth * Math.sin(6.283185307 * ph); let p = this.choW - d; if (p < 0) p += this.choN; const i0 = Math.floor(p), f = p - i0, i1 = i0 + 1 >= this.choN ? 0 : i0 + 1; return buf[i0] * (1 - f) + buf[i1] * f; };
        const wl = 0.675 * (rd(this.choL, this.choPh) + rd(this.choR, this.choPh + 0.5)), wr = 0.675 * (rd(this.choR, this.choPh + 0.25) + rd(this.choL, this.choPh + 0.75));
        this.choW = this.choW + 1 === this.choN ? 0 : this.choW + 1;
        l += (wl - l) * choMix * 0.7; r += (wr - r) * choMix * 0.7;
      }
      // --- delay (Purrrverb shimmer delay: Studio, Tape, Pong, Modulated, Reverse) ---
      if (dlOn) { if (gl) { if (Math.floor((this.beat + bInc) / gl) !== Math.floor(this.beat / gl)) this.dly.reset(); } else if (rstM === 1 && this.noteRst) this.dly.reset(); }
      this.noteRst = false; this.beat += bInc;
      if (dlOn) { this.dTms += (dTarget - this.dTms) * 0.0006; dp.timeMs = this.dTms; this.dly.process(l, r, dp); l = this.dly.oL; r = this.dly.oR; this.dHold = dlyMix > 0.001 ? sr * 8 : Math.max(0, this.dHold - 1); }
      // --- reverb (Purrrverb: plate, hall, velvet, room, chamber, arena, shimmer, Lexicat) ---
      if (rvOn) { this.rev.process(l, r, rs); l = this.rev.oL; r = this.rev.oR; }
      // --- OTT: three bands, each with downward and upward compression, blended with the aligned dry ---
      if (otOn) {
        const split = (x, c) => {
          const lo = B(O.lo1.f1, B(O.lo1.f2, x, c, 1), c, 0), hi = B(O.hi1.f1, B(O.hi1.f2, x, c, 1), c, 0);
          const mlo = B(O.lo2.f1, B(O.lo2.f2, hi, c, 1), c, 0), mhi = B(O.hi2.f1, B(O.hi2.f2, hi, c, 1), c, 0);
          const aplo = B(O.apLo.f1, B(O.apLo.f2, lo, c, 1), c, 0) + B(O.apHi.f1, B(O.apHi.f2, lo, c, 1), c, 0);
          return [aplo, mlo, mhi];
        };
        const bl = split(l, 0), br = split(r, 1);
        let oL = 0, oR = 0, dL = 0, dR = 0;
        for (let b = 0; b < 3; b++) {
          const pk = Math.max(Math.abs(bl[b]), Math.abs(br[b])); const e = O.env[b]; O.env[b] += (pk - e) * (pk > e ? O.aA : O.aR[b]);
          const db = 20 * Math.log10(O.env[b] + 1e-9); let gd = 0;
          if (db > -16) gd = -(db + 16) * 0.75; else if (db > -62) gd = Math.min(18, (-16 - db) * 0.6) * Math.min(1, (db + 62) / 12);
          O.gain[b] += (gd - O.gain[b]) * 0.01;
          const gl = Math.pow(10, O.gain[b] / 20) * (b === 0 ? 1.15 : b === 1 ? 1.0 : 1.2);
          oL += bl[b] * gl; oR += br[b] * gl; dL += bl[b]; dR += br[b];
        }
        l = dL + (oL - dL) * ott; r = dR + (oR - dR) * ott;
      }
      // --- Dance Master 2: four bands (113 / 1374 / 8152 Hz), compressor per band, phase aligned dry blend ---
      if (dmOn) {
        const pair = (f, x, c) => [B(f.f1, B(f.f2, x, c, 1), c, 0)];
        const lo = (f, x, c) => B(f.f1, B(f.f2, x, c, 1), c, 0);
        const split = (x, c) => {
          const b1 = lo(D.l1, x, c), r1 = lo(D.h1, x, c);
          const b2 = lo(D.l2, r1, c), r2 = lo(D.h2, r1, c);
          const b3 = lo(D.l3, r2, c), b4 = lo(D.h3, r2, c);
          const ap = (a, bb, v) => lo(a, v, c) + lo(bb, v, c);
          return [ap(D.a3l, D.a3h, ap(D.a2l, D.a2h, b1)), ap(D.a3l_b, D.a3h_b, b2), b3, b4];
        };
        const bl = split(l, 0), br = split(r, 1); let wL = 0, wR = 0, dL = 0, dR = 0;
        for (let b = 0; b < 4; b++) {
          const pk = Math.max(Math.abs(bl[b]), Math.abs(br[b])), e = D.env[b]; D.env[b] = pk > e ? D.aA[b] * e + (1 - D.aA[b]) * pk : D.aR[b] * e + (1 - D.aR[b]) * pk;
          const db = 20 * Math.log10(D.env[b] + 1e-9), over = db - dmTh, tgt = over > 0 ? over * (1 - 1 / DM_RATIO[b]) : 0;
          D.gr[b] += (tgt - D.gr[b]) * (tgt > D.gr[b] ? 1 - D.aA[b] : 1 - D.aR[b]);
          const mkp = -dmTh * (1 - 1 / DM_RATIO[b]) * 0.4, g = Math.pow(10, (mkp - D.gr[b]) * dmAmtB[b] / 20);
          wL += bl[b] * g; wR += br[b] * g; dL += bl[b]; dR += br[b];
        }
        l = dL + (wL * dmOutG - dL) * dmMix; r = dR + (wR * dmOutG - dR) * dmMix;
      }
      inL[i] = l; inR[i] = r;
    }
    for (let e = 0; e < eqAct.length; e++) { const a = eqAct[e]; if (a.det) { const db = 20 * Math.log10(this.eqEnv[a.n] + 1e-9); this.eqKd[a.n] = pSstep((db - a.thr) / 6 + 0.5); this.eqDyn[a.n] = this.eqKd[a.n]; } else { this.eqKd[a.n] = 0; this.eqDyn[a.n] = 0; } }
    this.opGR = opOn ? OP.gr : 0; if (!opOn) { OP.gf = 0; OP.gs = 0; OP.env = 0; OP.gr = 0; }
    for (let b = 0; b < 4; b++) this.dmGR[b] = dmOn ? this.dm.gr[b] * dmAmtB[b] : 0;
    // --- lookahead limiter (always on): ceiling -0.3 dBFS, 1.5 ms lookahead, 80 ms release ---
    const C = 0.966, la = this.la;
    for (let i = 0; i < m; i++) {
      const p = this.limPos, l = inL[i], r = inR[i];
      const need = Math.min(1, C / Math.max(Math.abs(l), Math.abs(r), 1e-9));
      this.limL[p] = l; this.limR[p] = r; this.limG[p] = need;
      let mn = 1; for (let k = 0; k < la; k++) { const v = this.limG[k]; if (v < mn) mn = v; }
      this.limSum += mn - this.limMin[p]; this.limMin[p] = mn;
      const box = this.limSum / la;
      this.limOut = box < this.limOut ? box : this.limOut + (box - this.limOut) * this.relC;
      const q = p + 1 === la ? 0 : p + 1;
      inL[i] = this.limL[q] * this.limOut; inR[i] = this.limR[q] * this.limOut;
      this.limPos = q;
    }
    this.limGR = -20 * Math.log10(this.limOut);
  }
}

class PawEngine {
  constructor(sr) {
    this.sr = sr;
    this.P = {};               // target params
    this.S = {};               // smoothed params
    this.smoothKeys = ['pmFenv','pmOscB','pmOscA','lfoAmt','aPW','bPW','mixA','mixB','mixN','cutoff','res','envAmt','kbd','volume','uniDetune','uniSpread','drift','aFine','bFine','pwmA','pwmB','m1a','m2a','m3a','m4a','m5a','m6a','m7a','m8a','mw','at','bend'];
    this.defaults = {
      pmFenv:0, pmOscB:0, pmOscA:0, pmDestA:1, pmDestF:0, pmDestM:0, pmExp:0, vmode:0,
      lfoRate:0.36, lfoAmt:0.0, lfoShape:1, lfoFreq:1, lfoPW:1, lfoFilt:0, lfoMode:0, lfoFM:0,
      lfo2Rate:0.4, lfo2Shape:0, lfo2Mode:0, meA:0, meD:0.5, meS:0, meR:0.4, mw:0, at:0, bend:0,
      m1s:0, m1d:0, m1a:0, m2s:0, m2d:0, m2a:0, m3s:0, m3d:0, m3a:0, m4s:0, m4d:0, m4a:0,
      m5s:0, m5d:0, m5a:0, m6s:0, m6d:0, m6a:0, m7s:0, m7d:0, m7a:0, m8s:0, m8d:0, m8a:0,
      glide:0, drift:0.3, uniVoices:6, uniDetune:0.32, uniSpread:0.7, layers:1, layerOct:0, layerSub:0,
      arp:0, seq:0, hold:0, arpMode:2, arpOct:2, arpGate:0.62, arpRate:2, bpm:128,
      aFreq:0, aPW:0.5, pwmA:0, pwmB:0, aSaw:1, aTri:0, aPulse:0, sync:0, aOct:0, aFine:0,
      bFreq:0, bPW:0.38, bSaw:0, bTri:0, bPulse:1, bKbd:1, bFine:0.07, bOct:0,
      mixA:0.62, mixB:0.5, mixN:0,
      cutoff:0.58, res:0.3, envAmt:0.36, kbd:0.5,
      fA:0.3, fD:0.52, fS:0.35, fR:0.5, aA:0.18, aD:0.45, aS:0.75, aR:0.58,
      volume:0.7, trim:0, poly:32, tune:0, velSens:0.55, os:4,
      ...FX_DEF
    };
    for (const k in this.defaults) { this.P[k] = this.defaults[k]; this.S[k] = this.defaults[k]; }
    this.maxPool = 272;
    this.voices = [];
    for (let i = 0; i < this.maxPool; i++) this.voices.push(this.newVoice());
    this.held = []; this.monoKey = -1; this.monoVel = 0.85;
    this.latched = [];
    this.chord = [0, 3, 7, 10];
    this.age = 0;
    this.lfoPh = 0; this.lfoSH = 0; this.lfoOut = 0; this.lfoSmooth = 0;
    this.rng = 22222;
    this.peakL = 0; this.peakR = 0; this.clipL = 0; this.clipR = 0;
    this.fx = new PawFx(sr); this.fxL = new Float64Array(16); this.fxR = new Float64Array(16);
    this.dcL = 0; this.dcR = 0; this.dcxL = 0; this.dcxR = 0;
    this.lastHz = 130.81;
    this.sAB = 0; this.sAA = 0; this.sBB = 0; this.syncPolT = 1; this.syncPol = 1;
    this.seqSteps = []; this.seqPos = 0; this.seqT = 0; this.seqNote = -1;
    this.arpPos = 0; this.arpT = 0; this.arpNote = -1; this.arpUp = 1;
    this.demo = null; this.demoT = 0; this.demoIdx = 0; this.demoOn = [];
    this.setOS(4);
  }
  newVoice() {
    return { on:false, gate:false, note:60, key:60, vel:1, pitch:60, target:60, age:0,
      pA:Math.random(), pB:Math.random(), triA:0, triB:0,
      s1:0, s2:0, s3:0, s4:0, fe:0, fst:0, ae:0, ast:0,
      lA:new Float64Array(7), lB:new Float64Array(7), tA:new Float64Array(7), tB:new Float64Array(7), fade:1, fadeStep:0, steal:false, det:0, pan:0, dr:0, drT:0, dRnd:0, cutRnd:0, uni:false, g:0 };
  }
  scopeHz() { let lo = 999; for (const v of this.voices) if (v.on && v.gate && !v.steal && v.note < lo) lo = v.note; return lo < 999 ? 440 * Math.pow(2, (lo + this.P.aFreq + 12 * this.P.aOct - 69) / 12) : this.lastHz; }
  rand() { this.rng = (this.rng * 1664525 + 1013904223) >>> 0; return this.rng / 4294967296; }
  setOS(os) {
    this.os = os; this.fsOS = this.sr * os;
    const N = 32 * os, fc = Math.min(20500, this.sr * 0.43) / this.fsOS;
    const h = new Float32Array(N); let sum = 0;
    const beta = 7.5, I0 = x => { let s = 1, t = 1; for (let k = 1; k < 25; k++) { t *= (x / (2 * k)) ** 2; s += t; } return s; };
    for (let i = 0; i < N; i++) {
      const m = i - (N - 1) / 2;
      const sinc = m === 0 ? 2 * fc : Math.sin(2 * Math.PI * fc * m) / (Math.PI * m);
      const r = 2 * i / (N - 1) - 1;
      h[i] = sinc * I0(beta * Math.sqrt(Math.max(0, 1 - r * r))) / I0(beta); sum += h[i];
    }
    for (let i = 0; i < N; i++) h[i] /= sum;
    this.fir = h; this.firN = N;
    this.osL = new Float64Array(os); this.osR = new Float64Array(os); this.bufL = new Float32Array(N * 2); this.bufR = new Float32Array(N * 2); this.bpos = 0;
    for (const v of this.voices) { v.s1 = v.s2 = v.s3 = v.s4 = 0; }
  }
  set(k, v) {
    if (k === 'os') { if (v !== this.os) this.setOS(v); this.P.os = v; return; }
    this.P[k] = v;
    if (this.smoothKeys.indexOf(k) < 0) this.S[k] = v;
    if (k === 'vmode' || k === 'uniVoices') { this.allOff(true); this.monoKey = -1; }
    if (k === 'hold' && !v) { this.latched = []; this.releaseNotHeld(); }
    if (k === 'arp' || k === 'seq') this.allOff(true);
  }
  // Overload guard: called about 30 times a second with the measured CPU load (1 = the whole audio budget).
  // Stays quiet normally. If the load stays above 85% for about 0.7 s it drops to ECO 2x, then halves the voice limit, so a heavy patch can never choke the browser.
  guard(ld) {
    this.hot = ld > 0.85 ? (this.hot || 0) + 1 : Math.max(0, (this.hot || 0) - 2);
    if (this.hot > 20) {
      this.hot = 0;
      if (this.P.os === 4) { this.set('os', 2); return 'eco'; }
      const p = this.P.poly; if (p > 8) { const n = Math.max(8, p >> 1); this.set('poly', n); return 'poly:' + n; }
    }
    return '';
  }
  // ---------- mapping helpers ----------
  tms(x) { return 0.001 * Math.pow(10000, Math.pow(Math.max(0, x), 0.6)); } // 1 ms .. 10 s, more travel in the musical middle
  lfoHz() { return 0.05 * Math.pow(600, this.P.lfoRate); } // 0.05 .. 30 Hz
  // ---------- notes ----------
  keyOn(n, vel) {
    if (this.held.indexOf(n) < 0) this.held.push(n);
    if (this.P.hold && this.latched.indexOf(n) < 0) this.latched.push(n);
    if (this.P.arp || this.P.seq) return;
    this.play(n, vel);
  }
  keyOff(n) {
    const i = this.held.indexOf(n); if (i >= 0) this.held.splice(i, 1);
    if (this.P.arp || this.P.seq) return;
    if (this.P.hold) return;
    const vm = this.P.vmode;
    if (vm >= 1 && vm <= 3) { // mono family: last note priority, fall back to the key still held
      if (n !== this.monoKey) return;
      if (this.held.length) this.monoPlay(this.held[this.held.length - 1], this.monoVel || 0.85, vm === 2);
      else { this.stop(n); this.monoKey = -1; }
      return;
    }
    this.stop(n);
  }
  play(n, vel) {
    this.fx.noteRst = true;   // delay CLEAR ON NOTE (arp and seq notes count too)
    if (this.P.lfoMode === 2) { this.lfoPh = 0; }
    if (this.P.lfo2Mode === 2) { this.lfo2Ph = 0; }
    const mode = this.P.vmode;
    if (mode >= 1 && mode <= 3) { this.monoPlay(n, vel, mode === 2); this.lastHz = 440 * Math.pow(2, (n - 69) / 12); return; }
    if (mode === 4) { // STACK: poly, each note gets its own stack of detuned, spread voices
      const U = Math.max(1, Math.min(Math.round(this.P.uniVoices), this.P.poly));
      for (const v of this.voices) if (v.on && v.uni && v.key === n && !v.steal) { v.steal = true; v.fadeStep = 1 / (0.003 * this.sr); }
      for (let i = 0; i < U; i++) {
        const x = U === 1 ? 0 : i / (U - 1) * 2 - 1;
        const v = this.startVoice(n, n, vel, x * this.uniDs(U), this.uniPan(i, U), Math.pow(U, -0.3), true);
        v.uni = U > 1; v.uniRnd = (this.rand() - 0.5) * 0.2; v.cutRnd = x * 0.15;
      }
      this.lastHz = 440 * Math.pow(2, (n - 69) / 12); return;
    }
    const notes = mode === 5 ? this.chord.map(iv => n + iv) : [n];
    for (const m of notes) this.startVoice(m, n, vel, 0, 0, notes.length > 1 ? 0.75 : 1);
    this.lastHz = 440 * Math.pow(2, (notes[0] - 69) / 12);
  }
  // Voices alternate left and right (like the Cobalt's Width), outer voices widest; the SPREAD knob scales it.
  uniPan(i, U) { if (U < 2) return 0; const x = i / (U - 1) * 2 - 1; return (i % 2 ? 1 : -1) * (0.78 + 0.22 * Math.abs(x)); }
  // the more voices in the stack, the wider the detune range, so 8x and 16x are clearly fatter than 2x
  uniDs(U) { return 0.7 + 0.3 * Math.log2(Math.max(2, U)); }
  // MONO / LEGATO / UNISON: one note at a time. UNISON stacks the Voices knob worth of detuned voices on that one note.
  monoPlay(n, vel, legato) {
    const U = this.P.vmode === 3 ? Math.max(1, Math.min(Math.round(this.P.uniVoices), this.P.poly)) : 1;
    const g = Math.pow(U, -0.3), ds = this.uniDs(U);
    const cur = this.voices.filter(v => v.on && v.mono && !v.steal);
    this.monoKey = n; this.monoVel = vel;
    if (cur.length === U) {
      cur.forEach((v, i) => {
        const x = U === 1 ? 0 : i / (U - 1) * 2 - 1;
        if (legato && v.gate) { v.note = n; v.key = n; v.target = n; if (this.P.glide <= 0.001) v.pitch = n; v.age = ++this.age; }
        else { this.trig(v, n, n, vel, x * ds, this.uniPan(i, U), g, false); v.uni = U > 1; v.mono = true; }
      });
    } else {
      for (const v of cur) { v.steal = true; v.fadeStep = 1 / (0.003 * this.sr); }
      for (let i = 0; i < U; i++) {
        const x = U === 1 ? 0 : i / (U - 1) * 2 - 1;
        const v = this.startVoice(n, n, vel, x * ds, this.uniPan(i, U), g, true);
        v.uni = U > 1; v.mono = true; v.uniRnd = (this.rand() - 0.5) * 0.2; v.cutRnd = x * 0.15;
      }
    }
    this.lastNote = n;
  }
  stop(n) {
    for (const v of this.voices) if (v.on && v.gate && v.key === n) v.gate = false;
  }
  startVoice(note, key, vel, det, pan, gain, uni) {
    const poly = this.P.poly;
    let active = 0, free = null, oldest = null;
    for (const v of this.voices) {
      if (v.on && !v.steal) { active++; if (!oldest || v.age < oldest.age) oldest = v; }
      else if (!v.on && !free) free = v;
    }
    // retrigger same key from current level (no click, no jump to zero)
    if (!uni) for (const v of this.voices) if (v.on && !v.steal && v.note === note && v.key === key && !v.uni) { this.trig(v, note, key, vel, det, pan, gain, false); return v; }
    if (active >= poly && oldest) { oldest.steal = true; oldest.fadeStep = 1 / (0.003 * this.sr); }
    if (!free) { // pool exhausted: hard reuse quietest stealing voice
      free = this.voices.reduce((a, b) => (a.fade < b.fade ? a : b));
    }
    this.trig(free, note, key, vel, det, pan, gain, true);
    return free;
  }
  trig(v, note, key, vel, det, pan, gain, fresh) {
    const glide = this.P.glide > 0.001;
    if (fresh) {
      v.pitch = glide ? (this.lastNote !== undefined ? this.lastNote : note) : note;
      v.s1 = v.s2 = v.s3 = v.s4 = 0; v.fe = 0; v.ae = 0; v.me = 0; v.triA = 0; v.triB = 0;
      v.pA = this.rand(); v.pB = this.rand(); for (let l = 0; l < 7; l++) { v.lA[l] = (v.pA * (l + 2) * 0.6180339 + 0.37 * (l + 1)) % 1; v.lB[l] = (v.pB * (l + 2) * 0.7548777 + 0.29 * (l + 1)) % 1; v.tA[l] = 0; v.tB[l] = 0; }
      v.cutRnd = (this.rand() - 0.5) * 0.6; v.dRnd = this.rand() * 6.28;
      v.tolA = this.rand() - 0.5; v.tolB = this.rand() - 0.5; v.tolT = this.rand() - 0.5; v.jit = 0; v.lpA = 0; v.lpB = 0; v.dcA = 0; v.dcB = 0;
      v.fade = 1; v.steal = false; v.on = true; v.onT = 0;
    }
    v.note = note; v.key = key; v.target = note; v.vel = vel; v.det = det; v.pan = pan; v.g = gain;
    v.gate = true; v.fst = 0; v.ast = 0; v.mst = 0; v.nRnd = this.rand() * 2 - 1; v.age = ++this.age; v.uni = false; v.mono = false;
    if (!glide) v.pitch = note;
    this.lastNote = note;
  }
  releaseNotHeld() { for (const v of this.voices) if (v.on && v.gate && this.held.indexOf(v.key) < 0) v.gate = false; }
  allOff(fast) {
    for (const v of this.voices) if (v.on) { v.gate = false; if (fast) { v.steal = true; v.fadeStep = 1 / (0.005 * this.sr); } }
    this.arpNote = -1; this.seqNote = -1;
  }
  panic() { this.held = []; this.latched = []; this.demo = null; this.allOff(true); }
  // ---------- arp / seq / demo (sample accurate) ----------
  stepClock(n) {
    const spb = 60 / this.P.bpm * this.sr;
    if (this.demo) {
      const len = this.demo.len * spb;
      for (let i = 0; i < n; i++) {
        // events sorted by t (beats)
        const t = this.demoT / spb;
        while (this.demoIdx < this.demo.ev.length && this.demo.ev[this.demoIdx][0] <= t) {
          const e = this.demo.ev[this.demoIdx++];
          this.keyOn(e[1], e[3] || 0.85); this.demoOn.push([e[1], e[0] + e[2]]);
        }
        for (let j = this.demoOn.length - 1; j >= 0; j--) if (this.demoOn[j][1] <= t) { this.keyOff(this.demoOn[j][0]); this.demoOn.splice(j, 1); }
        this.demoT++;
        if (this.demoT >= len) { this.demoT = 0; this.demoIdx = 0; for (const o of this.demoOn) this.keyOff(o[0]); this.demoOn = []; }
      }
    }
    if (this.P.arp) {
      const notes = (this.P.hold ? this.latched : this.held).slice().sort((a, b) => a - b);
      const div = [1, 0.5, 0.25, 0.125][this.P.arpRate] || 0.25;
      const stepLen = div * spb, gateLen = stepLen * this.P.arpGate;
      for (let i = 0; i < n; i++) {
        if (this.arpT === 0 && notes.length) {
          const seq = []; for (let o = 0; o < this.P.arpOct; o++) for (const m of notes) seq.push(m + 12 * o);
          let idx;
          const L = seq.length, mode = this.P.arpMode;
          if (mode === 0) idx = this.arpPos % L;
          else if (mode === 1) idx = L - 1 - (this.arpPos % L);
          else if (mode === 2) { const P2 = Math.max(1, 2 * L - 2); const q = this.arpPos % P2; idx = q < L ? q : P2 - q; }
          else idx = Math.floor(this.rand() * L);
          this.arpNote = seq[idx]; this.play(this.arpNote, 0.85); this.arpPos++;
        }
        if (this.arpT === Math.floor(gateLen) && this.arpNote >= 0) { this.stop(this.arpNote); this.arpNote = -1; }
        this.arpT++; if (this.arpT >= stepLen) this.arpT = 0;
        if (!notes.length) { this.arpPos = 0; }
      }
    } else if (this.P.seq && this.seqSteps.length) {
      const stepLen = 0.25 * spb, gateLen = stepLen * 0.6;
      const tr = this.held.length ? this.held[this.held.length - 1] - this.seqSteps[0] : 0;
      for (let i = 0; i < n; i++) {
        if (this.seqT === 0) { this.seqNote = this.seqSteps[this.seqPos % this.seqSteps.length] + tr; this.play(this.seqNote, 0.85); this.seqPos++; }
        if (this.seqT === Math.floor(gateLen) && this.seqNote >= 0) { this.stop(this.seqNote); this.seqNote = -1; }
        this.seqT++; if (this.seqT >= stepLen) this.seqT = 0;
      }
    }
  }
  // ---------- render ----------
  render(L, R, n) {
    this.stepClock(n);
    for (let i0 = 0; i0 < n; i0 += 16) this.sub(L, R, i0, Math.min(16, n - i0));
  }
  sub(L, R, i0, m) {
    const P = this.P, S = this.S, sr = this.sr, OS = this.os, fsOS = this.fsOS;
    const sm = 1 - Math.exp(-m / (0.010 * sr));
    const keys = this.smoothKeys;
    for (let q = 0; q < keys.length; q++) { const key = keys[q]; S[key] += (P[key] - S[key]) * sm; }
    // control rate (every 16 samples): LFO, coefficients
    const lfoInc = (P.lfoMode === 1 ? (P.bpm / 60) / [4, 2, 1, 0.5, 0.25, 0.125][Math.min(5, Math.floor(P.lfoRate * 6))] : this.lfoHz()) / sr;
    this.lfoPh += lfoInc * m; if (this.lfoPh >= 1) { this.lfoPh -= Math.floor(this.lfoPh); this.lfoSH = this.rand() * 2 - 1; }
    const shp = (sh, ph, rnd) => sh === 0 ? Math.sin(6.283185307 * ph) : sh === 1 ? 1 - 4 * Math.abs(ph - 0.5) : sh === 2 ? 2 * ph - 1 : sh === 3 ? 1 - 2 * ph : sh === 4 ? (ph < 0.5 ? 1 : -1) : rnd;
    const lfoSm = 1 - Math.exp(-m / (0.004 * sr));
    this.lfoSmooth += (shp(P.lfoShape, this.lfoPh, this.lfoSH) - this.lfoSmooth) * lfoSm;
    // LFO 2 (matrix source): free 0.05 to 30 Hz, or tempo divisions
    const l2Inc = (P.lfo2Mode === 1 ? (P.bpm / 60) / [4, 2, 1, 0.5, 0.25, 0.125][Math.min(5, Math.floor(P.lfo2Rate * 6))] : 0.05 * Math.pow(600, P.lfo2Rate)) / sr;
    this.lfo2Ph = (this.lfo2Ph || 0) + l2Inc * m; if (this.lfo2Ph >= 1) { this.lfo2Ph -= Math.floor(this.lfo2Ph); this.lfo2SH = this.rand() * 2 - 1; }
    this.lfo2Smooth = (this.lfo2Smooth || 0) + (shp(P.lfo2Shape, this.lfo2Ph, this.lfo2SH || 0) - (this.lfo2Smooth || 0)) * lfoSm;
    const L1 = this.lfoSmooth, L2 = this.lfo2Smooth;
    // mod matrix: active slots (source, destination, smoothed depth)
    const mx = this.mxSlots || (this.mxSlots = []); mx.length = 0;
    for (let j = 1; j <= 8; j++) { const sj = P['m' + j + 's'], dj = P['m' + j + 'd'], aj = S['m' + j + 'a']; if (sj > 0 && dj > 0 && Math.abs(aj) > 1e-4) mx.push(sj, dj, aj); }
    const meAc = 1 - Math.exp(-1.25 * m / (this.tms(P.meA) * sr)), meDc = 1 - Math.exp(-4.6 * m / (Math.max(0.001, this.tms(P.meD)) * sr)), meRc = 1 - Math.exp(-4.6 * m / (Math.max(0.003, this.tms(P.meR)) * sr));
    const ec = t => 1 - Math.exp(-4.6 / (Math.max(t, 0.001) * sr));
    const fAc = 1 - Math.exp(-1.25 / (this.tms(P.fA) * sr)), fDc = ec(this.tms(P.fD)), fRc = ec(this.tms(P.fR));
    const aAc = 1 - Math.exp(-1.25 / (this.tms(P.aA) * sr)), aDc = ec(this.tms(P.aD)), aRc = ec(Math.max(0.003, this.tms(P.aR)));
    const glideC = P.glide < 0.001 ? 1 : 1 - Math.exp(-4.6 * m / ((0.002 + 2.5 * P.glide * P.glide) * sr));
    const tune = P.tune / 100;
    const aSaw = P.aSaw, aTri = P.aTri, aPul = P.aPulse, bSaw = P.bSaw, bTri = P.bTri, bPul = P.bPulse, sync = P.sync;
    const aOn = aSaw + aTri + aPul, bOn = bSaw + bTri + bPul;
    const aNorm = aOn ? 1 / Math.sqrt(aOn) : 0, bNorm = bOn ? 1 / Math.sqrt(bOn) : 0;
    const cutBase = 20 * Math.pow(1000, S.cutoff);
    const kG = 4.05 * Math.pow(S.res, 1.15);
    const fmax = Math.min(24000, fsOS * 0.22);
    // FM: linear through-zero by default (DC-blocked modulator, average pitch stays put); pmExp = 1 gives the classic analog
    // exponential poly mod, which also bends the average pitch.
    const pmExp = P.pmExp, fmK = x => pmExp ? x * 30 / 12 : 4 * x * x;
    const pmDestA = P.pmDestA, pmDestF = P.pmDestF, pmDestM = P.pmDestM, kDc = 1 - Math.exp(-2 * Math.PI * 4 / fsOS);
    const piOS = Math.PI / fsOS, velS = P.velSens, kSlew = 1 - Math.exp(-2 * Math.PI * 16000 / fsOS);
    // oscillator layers: extra detuned / octave copies of both oscillators inside every voice (cheap, one filter per voice).
    // Layer gains glide in and out (10 ms) so changing LAYERS never clicks.
    const NLt = Math.min(7, Math.max(0, Math.round(P.layers) - 1));
    const lr = this.lr || (this.lr = new Float64Array(7)), lg = this.lg || (this.lg = new Float64Array(7)), lw = this.lw || (this.lw = new Float64Array(7));
    const dc = 4 + S.uniDetune * 36, ex = [];
    if (P.layerOct) ex.push(1200 + dc * 0.5);
    if (P.layerSub) ex.push(-1200 - dc * 0.5);
    ex.push(dc, -dc, dc * 2, -dc * 2, dc * 1.5, -dc * 1.5, dc * 0.5, -dc * 0.5);   // first three unchanged so old sounds stay the same
    let NL = 0, w2s = 0;
    for (let l = 0; l < 7; l++) {
      lg[l] += ((l < NLt ? 1 : 0) - lg[l]) * sm; if (lg[l] < 0.0005 && l >= NLt) lg[l] = 0;
      lr[l] = exp2(ex[l] / 1200); lw[l] = 0.8 * lg[l]; w2s += lw[l] * lw[l]; if (lg[l] > 0) NL = l + 1;
    }
    const lNorm = 1 / Math.sqrt(1 + w2s);
    const vs = this.voices;
    const osL = this.osL, osR = this.osR, NB = m * OS;
    if (!this.mixL || this.mixL.length < 16 * OS) { this.mixL = new Float64Array(16 * 8); this.mixR = new Float64Array(16 * 8); }
    const mxL = this.mixL, mxR = this.mixR;
    for (let t = 0; t < NB; t++) { mxL[t] = 0; mxR[t] = 0; }
    // sync phase-cancel guard: when A is locked to B, keep A's polarity so it adds to B instead of cancelling
    const pol0 = this.syncPol, polT = sync ? this.syncPolT : 1;
    const pol1 = pol0 + Math.max(-1, Math.min(1, polT - pol0)) * Math.min(1, m / (0.010 * sr) * 2);
    this.syncPol = pol1; const polStep = (pol1 - pol0) / (m * OS);
    let cAB = 0, cAA = 0, cBB = 0;
    let stereo = false, rng = this.rng;
    for (let vi = 0; vi < vs.length; vi++) {
      const v = vs[vi]; if (!v.on) continue;
      v.pitch += (v.target - v.pitch) * glideC;
      v.dRnd += 0.7 * m / sr * 6.283 * (1 + (vi % 7) * 0.13);
      v.jit = v.jit * 0.97 + (this.rand() - 0.5) * 0.004;
      const drift = S.drift * (0.06 * (Math.sin(v.dRnd) + 0.5 * Math.sin(v.dRnd * 2.31 + vi)) + v.jit);
      // stacked voices also wander slowly and independently (a few cents, 0.2 to 0.6 Hz) so the beating keeps moving
      const uniDet = v.uni ? (v.det * S.uniDetune * 0.5 + (v.uniRnd || 0) * S.uniDetune * 0.1 + (0.02 + 0.06 * S.uniDetune) * (0.65 * Math.sin(v.dRnd * 0.45 + vi * 1.3) + 0.35 * Math.sin(v.dRnd * 0.19 + vi * 2.7))) : 0;
      // mod envelope (per voice, control rate)
      if (v.gate) { if (!v.mst) { v.me += (1.3 - v.me) * meAc; if (v.me >= 1) { v.me = 1; v.mst = 1; } } else v.me += (P.meS - v.me) * meDc; } else v.me -= v.me * meRc;
      // matrix sums
      let mP = 0, mPA = 0, mPB = 0, mPWA = 0, mPWB = 0, mCut = 0, mRes = 0, mFB = 0, mFA = 0, mMA = 0, mMB = 0, mN = 0, mAmp = 0, mPan = 0, mL1 = 0, mEnv = 0;
      for (let q = 0; q < mx.length; q += 3) {
        const sj = mx[q], a = mx[q + 2];
        const x = a * (sj === 1 ? L1 : sj === 2 ? L2 : sj === 3 ? v.fe : sj === 4 ? v.ae : sj === 5 ? v.me : sj === 6 ? v.vel : sj === 7 ? S.mw : sj === 8 ? Math.max(-1, Math.min(1, (v.pitch - 60) / 48)) : sj === 9 ? S.at : v.nRnd);
        switch (mx[q + 1]) {
          case 1: mP += x * 24; break; case 2: mPA += x * 24; break; case 3: mPB += x * 24; break;
          case 4: mPWA += x * 0.45; break; case 5: mPWB += x * 0.45; break; case 6: mCut += x * 60; break; case 7: mRes += x; break;
          case 8: mFB += x; break; case 9: mFA += x; break; case 10: mMA += x; break; case 11: mMB += x; break; case 12: mN += x; break;
          case 13: mAmp += x; break; case 14: mPan += x; break; case 15: mL1 += x; break; default: mEnv += x;
        }
      }
      const la = Math.max(0, Math.min(1, S.lfoAmt + mL1)), lfo = L1 * la;
      const lfoPitch = P.lfoFreq ? lfo * 2.0 : 0, lfoPW = P.lfoPW ? lfo * 0.42 : 0, lfoCut = P.lfoFilt ? lfo * 36 : 0;
      const fmMul = P.lfoFM ? 1 + lfo : 1, cl01 = x => x < 0 ? 0 : x > 1 ? 1 : x;
      const pmB = fmK(cl01(S.pmOscB * fmMul + mFB)), pmAB = fmK(cl01(S.pmOscA * fmMul + mFA)), pmBF = pmDestF ? cl01(S.pmOscB + mFB) * 2 : 0;
      const mixA = cl01(S.mixA + mMA), mixB = cl01(S.mixB + mMB), mixN = cl01(S.mixN + mN) * 0.6;
      const resV = cl01(S.res + mRes), k = mRes ? 4.05 * Math.pow(resV, 1.15) : kG, comp = 1 + k * 0.42, envAmtV = Math.max(-1, Math.min(1, S.envAmt + mEnv));
      const base = v.pitch + tune + drift + uniDet + lfoPitch + mP + 2 * S.bend;
      const pAst = base + mPA + P.aFreq + 12 * P.aOct + S.aFine + v.tolA * S.drift * 0.05;
      const pBst = (P.bKbd ? base : 24 + tune + lfoPitch + mP) + mPB + P.bFreq + 12 * P.bOct + S.bFine + v.tolB * S.drift * 0.05;
      const fA0 = 440 * exp2((pAst - 69) / 12) / fsOS;
      const dtB = Math.min(0.45, 440 * exp2((pBst - 69) / 12) / fsOS);
      const pwA = Math.min(0.95, Math.max(0.05, S.aPW + lfoPW + mPWA + S.pwmA * 0.42 * L1)), pwB = Math.min(0.95, Math.max(0.05, S.bPW + lfoPW + mPWB + S.pwmB * 0.42 * L1));
      const kt = S.kbd * (v.pitch - 60);
      const ampBase = (1 - velS + velS * v.vel) * v.g * 0.42 * Math.max(0, Math.min(2, 1 + mAmp));
      let gl = 1, gr = 1;
      if ((v.pan !== 0 && S.uniSpread > 0.001) || mPan !== 0) { const a = (Math.max(-1, Math.min(1, v.pan * S.uniSpread + mPan)) + 1) * 0.785398; gl = Math.cos(a) * 1.4142; gr = Math.sin(a) * 1.4142; stereo = true; }
      const lA = v.lA, lB = v.lB, tA = v.tA, tB = v.tB;
      const lrv = this.lrv || (this.lrv = new Float64Array(7)), wd = 1.5 + 4 * S.uniDetune;
      for (let l = 0; l < NL; l++) lrv[l] = lr[l] * exp2(wd * Math.sin(v.dRnd * 0.35 + l * 2.1 + vi * 0.9) / 1200);
      let aPend = v.aPend || 0, lpA = v.lpA || 0, lpB = v.lpB || 0, dcA = v.dcA || 0, dcB = v.dcB || 0;
      let s1 = v.s1, s2 = v.s2, s3 = v.s3, s4 = v.s4, pa = v.pA, pb = v.pB, ta = v.triA, tb = v.triB, bPrev = v.bLast || 0;
      const tf = 1 + v.tolT * S.drift * 0.08, fAcv = Math.min(1, fAc * tf), fDcv = Math.min(1, fDc * tf), aDcv = Math.min(1, aDc / tf);
      let fe = v.fe, ae = v.ae, fst = v.fst, ast = v.ast, fade = v.fade, dead = false;
      let onT = v.onT === undefined ? 1e9 : v.onT; const onN = Math.max(1, Math.round(0.0028 * sr)); // smooth 2.8 ms onset: a 1 ms attack stays snappy but never clicks
      const gate = v.gate;
      for (let i = 0; i < m; i++) {
        if (gate) {
          if (fst === 0) { fe += (1.3 - fe) * fAcv; if (fe >= 1) { fe = 1; fst = 1; } } else fe += (P.fS - fe) * fDcv;
          if (ast === 0) { ae += (1.3 - ae) * aAc; if (ae >= 1) { ae = 1; ast = 1; } } else ae += (P.aS - ae) * aDcv;
        } else { fe -= fe * fRc; ae -= ae * aRc; }
        if (v.steal) { fade -= v.fadeStep; if (fade <= 0) { fade = 0; dead = true; } }
        const cutSt = envAmtV * 72 * fe + kt + lfoCut + mCut + v.cutRnd + (pmDestF ? S.pmFenv * 48 * fe : 0);
        let fcB = cutBase * exp2(cutSt / 12);
        const pmA = pmDestA ? S.pmFenv * 4 * fe : 0;  // octaves
        let onG = 1; if (onT < onN) { const q = onT / onN; onG = q * q * (3 - 2 * q); onT++; }
        const ampG = ae * ampBase * fade * onG;
        const fA1 = fA0 * exp2(pmA);
        const fmS = pmDestM ? fe : 1, pmBi = pmB * fmS, pmABi = pmAB * fmS;
        for (let o = 0; o < OS; o++) {
          let dtBm = dtB;
          if (pmABi !== 0) { dcA += (lpA - dcA) * kDc; dtBm = pmExp ? dtB * exp2(pmABi * lpA) : dtB * (1 + pmABi * (lpA - dcA)); if (dtBm > 0.45) dtBm = 0.45; else if (dtBm < -0.45) dtBm = -0.45; }
          pb += dtBm; let wrapB = false; if (pb >= 1) { pb -= 1; wrapB = true; } else if (pb < 0) pb += 1;
          let bo = 0;
          if (bSaw) bo += 2 * pb - 1 - blep(pb, dtBm);
          if (bPul) bo += (pb < pwB ? 1 : -1) + blep(pb, dtBm) - blep(frac(pb - pwB + 1), dtBm);
          if (bTri) { tb = tb * 0.9995 + ((pb < 0.5 ? 1 : -1) + blep(pb, dtBm) - blep(frac(pb + 0.5), dtBm)) * 4 * dtBm; bo += tb; }
          if (NL) for (let l = 0; l < NL; l++) {
            const dl = Math.min(0.45, dtBm * lrv[l]); let p = lB[l] + dl; if (p >= 1) p -= 1; else if (p < 0) p += 1; lB[l] = p; let w = 0;
            if (bSaw) w += 2 * p - 1 - blep(p, dl);
            if (bPul) w += (p < pwB ? 1 : -1) + blep(p, dl) - blep(frac(p - pwB + 1), dl);
            if (bTri) { const t = tB[l] * 0.9995 + ((p < 0.5 ? 1 : -1) + blep(p, dl) - blep(frac(p + 0.5), dl)) * 4 * dl; tB[l] = t; w += t; }
            bo += w * lw[l];
          }
          bo *= bNorm * lNorm; lpB += (bo - lpB) * kSlew; bo = lpB;
          let dtA = fA1;
          if (pmBi !== 0) { dcB += (bPrev - dcB) * kDc; dtA = pmExp ? fA1 * exp2(pmBi * bPrev) : fA1 * (1 + pmBi * (bPrev - dcB)); if (dtA > 0.45) dtA = 0.45; else if (dtA < -0.45) dtA = -0.45; }
          const paPrev = pa;
          pa += dtA;
          let ao = 0, prevCorr = 0;
          if (sync && wrapB && dtBm > 0 && dtA > 0) {
            // hard sync with a band-limited reset: event d samples ago, jump smoothed over the two nearest samples
            const d = pb / dtBm, paE = frac(paPrev + dtA * (1 - d)), r1 = -(1 - d) * (1 - d) * 0.5, r0 = d * d * 0.5;
            pa = dtA * d;
            if (aSaw) { const h = -2 * paE; ao += 2 * pa - 1 + h * r1; prevCorr += h * r0; }
            if (aPul) { const h = 1 - (paE < pwA ? 1 : -1); ao += (pa < pwA ? 1 : -1) + h * r1; prevCorr += h * r0; }
            if (aTri) { ta = ta * 0.9995 + (pa < 0.5 ? 1 : -1) * 4 * dtA; ao += ta; }
          } else {
            if (pa >= 1 || pa < 0) pa -= Math.floor(pa);
            if (aSaw) ao += 2 * pa - 1 - blep(pa, dtA);
            if (aPul) ao += (pa < pwA ? 1 : -1) + blep(pa, dtA) - blep(frac(pa - pwA + 1), dtA);
            if (aTri) { ta = ta * 0.9995 + ((pa < 0.5 ? 1 : -1) + blep(pa, dtA) - blep(frac(pa + 0.5), dtA)) * 4 * dtA; ao += ta; }
          }
          // one-sample delay so the sync correction can reach the sample before the reset
          const aOut = (aPend + prevCorr) * aNorm; aPend = ao; ao = aOut;
          if (NL && !sync) {
            let sumL = 0;
            for (let l = 0; l < NL; l++) {
              const dl = Math.min(0.45, dtA * lrv[l]); let p = lA[l] + dl; if (p >= 1) p -= 1; else if (p < 0) p += 1; lA[l] = p; let w = 0;
              if (aSaw) w += 2 * p - 1 - blep(p, dl);
              if (aPul) w += (p < pwA ? 1 : -1) + blep(p, dl) - blep(frac(p - pwA + 1), dl);
              if (aTri) { const t = tA[l] * 0.9995 + ((p < 0.5 ? 1 : -1) + blep(p, dl) - blep(frac(p + 0.5), dl)) * 4 * dl; tA[l] = t; w += t; }
              sumL += w * lw[l];
            }
            ao = (ao + sumL * aNorm) * lNorm;
          }
          if (sync) { cAB += ao * bo; cAA += ao * ao; cBB += bo * bo; }
          ao *= pol0 + polStep * (i * OS + o);
          lpA += (ao - lpA) * kSlew; ao = lpA;
          bPrev = bo;
          let x = mixA * ao + mixB * bo;
          if (mixN > 0) { rng = (rng * 1664525 + 1013904223) >>> 0; x += mixN * (rng / 2147483648 - 1); }
          let fc = pmBF !== 0 ? fcB * exp2(pmBF * bo) : fcB;
          if (fc < 15) fc = 15; else if (fc > fmax) fc = fmax;
          const w = fc * piOS, w2 = w * w, g = w * (15 - w2) / (15 - 6 * w2);
          const G = g / (1 + g), beta = 1 / (1 + g), G2 = G * G, G3 = G2 * G, G4 = G3 * G;
          let xm = x * 0.8; xm = xm > 3 ? 1 : xm < -3 ? -1 : xm * (27 + xm * xm) / (27 + 9 * xm * xm); const u = xm * 1.25 * comp;
          const y4e = (G4 * u + beta * (G3 * s1 + G2 * s2 + G * s3 + s4)) / (1 + k * G4);
          let xin = u - k * y4e; xin = xin > 3 ? 1 : xin < -3 ? -1 : xin * (27 + xin * xin) / (27 + 9 * xin * xin);
          let vv = (xin - s1) * G; const y1 = vv + s1; s1 = y1 + vv;
          let q = y1 * 0.7; q = q > 3 ? 1 : q < -3 ? -1 : q * (27 + q * q) / (27 + 9 * q * q);
          vv = (q * 1.4286 - s2) * G; const y2 = vv + s2; s2 = y2 + vv;
          q = y2 * 0.7; q = q > 3 ? 1 : q < -3 ? -1 : q * (27 + q * q) / (27 + 9 * q * q);
          vv = (q * 1.4286 - s3) * G; const y3 = vv + s3; s3 = y3 + vv;
          vv = (y3 - s4) * G; const y4 = vv + s4; s4 = y4 + vv;
          const out = y4 * ampG, idx = i * OS + o;
          mxL[idx] += out * gl; mxR[idx] += out * gr;
        }
      }
      v.s1 = s1; v.s2 = s2; v.s3 = s3; v.s4 = s4; v.pA = pa; v.pB = pb; v.triA = ta; v.triB = tb; v.bLast = bPrev; v.aPend = aPend; v.lpA = lpA; v.lpB = lpB; v.dcA = dcA; v.dcB = dcB;
      v.fe = fe; v.ae = ae; v.fst = fst; v.ast = ast; v.fade = fade; v.onT = onT;
      if (dead || (!gate && ae < 1e-4)) { v.on = false; v.steal = false; }
    }
    this.rng = rng;
    if (sync) {
      const dk = Math.exp(-m / (0.030 * sr));
      this.sAB = this.sAB * dk + cAB; this.sAA = this.sAA * dk + cAA; this.sBB = this.sBB * dk + cBB;
      const corr = this.sAB / Math.sqrt(this.sAA * this.sBB + 1e-12);
      if (corr < -0.06) this.syncPolT = -1; else if (corr > 0.06) this.syncPolT = 1;
    } else { this.sAB = this.sAA = this.sBB = 0; }
    // decimate (mono fast path when nothing is panned)
    const fir = this.fir, N = this.firN, bufL = this.bufL, bufR = this.bufR;
    let pkL = this.peakL, pkR = this.peakR;
    const vol = S.volume, mg = masterGain(vol) * Math.pow(10, (P.trim || 0) / 20);
    for (let i = 0; i < m; i++) {
      for (let o = 0; o < OS; o++) {
        const p = this.bpos, idx = i * OS + o; bufL[p] = bufL[p + N] = mxL[idx]; bufR[p] = bufR[p + N] = mxR[idx];
        this.bpos = p + 1 === N ? 0 : p + 1;
      }
      const b0 = this.bpos; let yl = 0, yr = 0;
      if (stereo || this.wasStereo > 0) { for (let t = 0; t < N; t++) { const h = fir[t]; yl += h * bufL[b0 + t]; yr += h * bufR[b0 + t]; } }
      else { for (let t = 0; t < N; t++) yl += fir[t] * bufL[b0 + t]; yr = yl; }
      const dl = yl - this.dcxL + 0.9995 * this.dcL; this.dcxL = yl; this.dcL = dl;
      const dr = yr - this.dcxR + 0.9995 * this.dcR; this.dcxR = yr; this.dcR = dr;
      this.fxL[i] = dl * mg; this.fxR[i] = dr * mg;
    }
    this.fx.run(this.fxL, this.fxR, m, P, P);
    for (let i = 0; i < m; i++) {
      const ol = this.fxL[i], or = this.fxR[i], al = Math.abs(ol), ar = Math.abs(or);
      if (al > pkL) pkL = al; if (ar > pkR) pkR = ar;
      if (al > 1) this.clipL = 1; if (ar > 1) this.clipR = 1;
      L[i0 + i] = softClip(ol); R[i0 + i] = softClip(or);
    }
    this.wasStereo = stereo ? N : Math.max(0, (this.wasStereo || 0) - m * OS);
    this.peakL = pkL; this.peakR = pkR;
  }
}
const EXP2T = new Float64Array(161); for (let i = 0; i < 161; i++) EXP2T[i] = Math.pow(2, i - 80);
function exp2(x) {
  if (x < -79) x = -79; else if (x > 79) x = 79;
  const i = Math.floor(x), f = x - i;
  return EXP2T[i + 80] * (1 + f * (0.6931471806 + f * (0.2402265070 + f * (0.0555041087 + f * (0.0096181291 + f * 0.0013333558)))));
}
function frac(x) { return x - Math.floor(x); }
function blep(t, dt) {
  if (t < dt) { const x = t / dt; return x + x - x * x - 1; }
  if (t > 1 - dt) { const x = (t - 1) / dt; return x * x + x + x + 1; }
  return 0;
}
function sat(x) { // smooth tanh-like, unity slope at 0
  if (x > 3) return 1; if (x < -3) return -1;
  const x2 = x * x; return x * (27 + x2) / (27 + 9 * x2);
}
// master: 0.7 = -3.1 dB (presets are levelled there); above 0.7 the range goes on up to +9.1 dB at 1.0
function masterGain(v) { return v * v * 1.43 * (v > 0.7 ? Math.pow(10, 6 * ((v - 0.7) / 0.3) / 20) : 1); }
function softClip(x) { // identity below knee, smooth to 1.0 above
  const T = 0.9, a = Math.abs(x);
  if (a <= T) return x;
  const y = T + (1 - T) * Math.tanh((a - T) / (1 - T));
  return x < 0 ? -y : y;
}
if (typeof module !== 'undefined') module.exports = { PawEngine };
