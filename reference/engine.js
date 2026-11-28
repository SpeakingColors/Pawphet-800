// Pawphet-800 engine v1 (mockup). Same maths will be ported to the C++ core.
// Smoothness: PolyBLEP saw/pulse, leaky-integrated BLEP square for triangle,
// 2x or 4x oversampled voices, ZDF ladder with soft feedback saturation,
// exponential analog-style envelopes, 10 ms parameter smoothing, 3 ms steal fades,
// Kaiser FIR decimation, smooth-knee safety clip after the meter tap.
// ---------- FX chain: drive, chorus, ping-pong delay, reverb, OTT, lookahead limiter ----------
// Everything is off by default (old sounds are unchanged). Order: drive, chorus, delay, reverb, OTT, limiter.
const FX_DIVS = [0.25, 0.5, 0.75, 1, 1.5, 2];                        // delay time in beats: 1/16, 1/8, 1/8., 1/4, 1/4., 1/2
const FX_KEYS = ['drive','choMix','choRate','choDepth','dlyMix','dlyDiv','dlyFb','dlyTone','revMix','revSize','revDamp','revPre','revLow','ottAmt'];
class PawFx {
  constructor(sr) {
    this.sr = sr;
    const z = n => new Float32Array(n);
    // drive (ADAA tanh)
    this.dx1 = [0, 0]; this.dy = 0;
    // chorus
    this.choN = Math.ceil(0.05 * sr); this.choL = z(this.choN); this.choR = z(this.choN); this.choW = 0; this.choPh = 0;
    // delay
    this.dN = Math.ceil(2.6 * sr); this.dL = z(this.dN); this.dR = z(this.dN); this.dW = 0; this.dT = 0.25 * 60 / 128 * sr; this.dLp = [0, 0];
    // reverb: 4-line FDN, input pre-delay and two allpass diffusers
    const k = sr / 44100;
    this.rBase = [1087, 1283, 1559, 1823].map(v => v * k);
    this.rMax = this.rBase.map(v => Math.ceil(v * 1.5 + 40));
    this.rBuf = this.rMax.map(n => z(n)); this.rPos = [0, 0, 0, 0]; this.rLp = [0, 0, 0, 0];
    this.rPreN = Math.ceil(0.1 * sr); this.rPre = z(this.rPreN); this.rPreW = 0;
    this.apN = [Math.round(142 * k), Math.round(107 * k)]; this.apB = this.apN.map(n => z(n)); this.apP = [0, 0];
    this.rHp = [0, 0]; this.rPh = [0, 0.7, 1.9, 3.1];
    // OTT: 3 bands
    this.ott = null; this.ottInit();
    // limiter
    this.la = Math.max(8, Math.round(0.0015 * sr)); this.limL = z(this.la); this.limR = z(this.la); this.limG = new Float32Array(this.la).fill(1);
    this.limMin = new Float32Array(this.la).fill(1); this.limPos = 0; this.limSum = this.la; this.limOut = 1;
    this.relC = 1 - Math.exp(-1 / (0.08 * sr));
    this.dHold = 0; this.rTail = 0; this.dIn = 0; this.dOut = 0; this.dG = 1; this.rmsC = 1 - Math.exp(-1 / (0.25 * sr));
    this.sm = {}; for (const key of FX_KEYS) this.sm[key] = 0;
    this.lat = this.la;
  }
  // 4th order Linkwitz-Riley (two cascaded Butterworth biquads), low and high
  static lr(f, sr, high) {
    const w = 2 * Math.PI * f / sr, c = Math.cos(w), s = Math.sin(w), a = s / Math.SQRT2;
    const a0 = 1 + a, b = high ? [(1 + c) / 2, -(1 + c), (1 + c) / 2] : [(1 - c) / 2, 1 - c, (1 - c) / 2];
    if (high) { b[0] = (1 + c) / 2; b[1] = -(1 + c); b[2] = (1 + c) / 2; }
    return { b0: b[0] / a0, b1: b[1] / a0, b2: b[2] / a0, a1: -2 * c / a0, a2: (1 - a) / a0, z: [[0, 0], [0, 0], [0, 0], [0, 0]] };
  }
  static lc(v) { const a = Math.abs(v); return a + Math.log(1 + Math.exp(-2 * a)) - 0.6931471805599453; }
  static sat(o, u, c) { const d = u - o.dx1[c]; const y = Math.abs(d) < 1e-4 ? Math.tanh(0.5 * (u + o.dx1[c])) : (PawFx.lc(u) - PawFx.lc(o.dx1[c])) / d; o.dx1[c] = u; return y; }
  static bq(f, x, ch, st) { // transposed direct form II, st = 0 or 1 (two stages), ch = 0/1
    const z = f.z[ch * 2 + st]; const y = f.b0 * x + z[0]; z[0] = f.b1 * x - f.a1 * y + z[1]; z[1] = f.b2 * x - f.a2 * y; return y;
  }
  ottInit() {
    const sr = this.sr, mk = (f, h) => ({ f1: PawFx.lr(f, sr, h), f2: PawFx.lr(f, sr, h) });
    this.ott = { lo1: mk(130, false), hi1: mk(130, true), lo2: mk(2800, false), hi2: mk(2800, true), apLo: mk(2800, false), apHi: mk(2800, true),
      env: [0, 0, 0], gain: [0, 0, 0], aA: 1 - Math.exp(-1 / (0.002 * sr)), aR: [0.15, 0.09, 0.06].map(t => 1 - Math.exp(-1 / (t * sr))) };
  }
  run(inL, inR, m, P, S) {          // processes m samples in place; reads FX_KEYS from S (smoothed) and bpm from P
    const sr = this.sr;
    const sm = 1 - Math.exp(-m / (0.012 * sr)); const sk = this.sm;
    for (const key of FX_KEYS) sk[key] += (S[key] - sk[key]) * sm;
    sk.dlyDiv = S.dlyDiv;
    const drive = sk.drive, choMix = sk.choMix, dlyMix = sk.dlyMix, revMix = sk.revMix, ott = sk.ottAmt;
    // fixed per-block coefficients
    const g = 1 + 9 * drive, dWet = Math.min(1, drive * 4);
    const choHz = 0.1 * Math.pow(30, sk.choRate), choInc = choHz / sr, choDepth = (0.0008 + 0.0038 * sk.choDepth) * sr, choBase = 0.0115 * sr;
    const beats = FX_DIVS[Math.min(5, Math.max(0, Math.round(sk.dlyDiv)))], dTarget = Math.min(this.dN - 4, beats * 60 / P.bpm * sr);
    const dFb = 0.9 * sk.dlyFb, dLpC = 1 - Math.exp(-2 * Math.PI * (1500 * Math.pow(8, sk.dlyTone)) / sr);
    const size = sk.revSize, rtLen = 0.6 + 0.9 * size, rt60 = 0.4 + 7 * Math.pow(size, 1.7);
    const rg = this.rBase.map(v => Math.pow(10, -3 * (v * rtLen) / (rt60 * sr)));
    const rLpC = 1 - Math.exp(-2 * Math.PI * (14000 * Math.pow(0.12, sk.revDamp)) / sr);
    const preS = Math.round(sk.revPre * 0.08 * sr), hpC = 1 - Math.exp(-2 * Math.PI * (20 * Math.pow(30, sk.revLow)) / sr);
    const O = this.ott;
    const drOn = drive > 0.001, choOn = choMix > 0.001, dlOn = dlyMix > 0.001, rvOn = revMix > 0.001 || this.rTail > 0, otOn = ott > 0.001;
    this.rTail = revMix > 0.001 ? sr * 4 : Math.max(0, (this.rTail || 0) - m);
    for (let i = 0; i < m; i++) {
      let l = inL[i], r = inR[i];
      // --- drive (first order ADAA tanh, level compensated, DC blocked by the master high-pass) ---
      if (drOn) {
        const wl0 = PawFx.sat(this, l * g, 0), wr0 = PawFx.sat(this, r * g, 1);
        this.dIn += (0.5 * (l * l + r * r) - this.dIn) * this.rmsC; this.dOut += (0.5 * (wl0 * wl0 + wr0 * wr0) - this.dOut) * this.rmsC;
        const tg = this.dOut > 1e-10 && this.dIn > 1e-10 ? Math.min(1.5, Math.max(0.2, Math.sqrt(this.dIn / this.dOut))) : 1; this.dG += (tg - this.dG) * 0.0005;
        const wl = wl0 * this.dG, wr = wr0 * this.dG; l += (wl - l) * dWet; r += (wr - r) * dWet;
      }
      // --- chorus ---
      if (choOn) {
        this.choL[this.choW] = l; this.choR[this.choW] = r;
        this.choPh += choInc; if (this.choPh >= 1) this.choPh -= 1;
        const rd = (buf, ph) => { const d = choBase + choDepth * Math.sin(6.283185307 * ph); let p = this.choW - d; if (p < 0) p += this.choN; const i0 = Math.floor(p), f = p - i0, i1 = i0 + 1 >= this.choN ? 0 : i0 + 1; return buf[i0] * (1 - f) + buf[i1] * f; };
        const wl = 0.675 * (rd(this.choL, this.choPh) + rd(this.choR, this.choPh + 0.5)), wr = 0.675 * (rd(this.choR, this.choPh + 0.25) + rd(this.choL, this.choPh + 0.75));
        this.choW = this.choW + 1 === this.choN ? 0 : this.choW + 1;
        l += (wl - l) * choMix * 0.7 + 0 ; r += (wr - r) * choMix * 0.7;
      }
      // --- ping-pong delay (mono in, taps cross over, feedback damped) ---
      if (dlOn || this.dHold > 0) {
        this.dT += (dTarget - this.dT) * 0.0006;
        let p = this.dW - this.dT; if (p < 0) p += this.dN; const i0 = Math.floor(p), f = p - i0, i1 = i0 + 1 >= this.dN ? 0 : i0 + 1;
        let tl = this.dL[i0] * (1 - f) + this.dL[i1] * f, tr = this.dR[i0] * (1 - f) + this.dR[i1] * f;
        this.dLp[0] += (tl - this.dLp[0]) * dLpC; this.dLp[1] += (tr - this.dLp[1]) * dLpC; tl = this.dLp[0]; tr = this.dLp[1];
        const mono = 0.5 * (l + r);
        this.dL[this.dW] = mono * dlyMix + tr * dFb; this.dR[this.dW] = tl * dFb;   // left line gets the input, then right feeds left
        this.dW = this.dW + 1 === this.dN ? 0 : this.dW + 1;
        l += tl * 1.0; r += tr * 1.0;
        this.dHold = dlOn ? sr * 6 : Math.max(0, (this.dHold || 0) - 1);
      }
      // --- reverb ---
      if (rvOn) {
        let x = 0.5 * (l + r);
        this.rPre[this.rPreW] = x; let pp = this.rPreW - preS; if (pp < 0) pp += this.rPreN; x = this.rPre[pp]; this.rPreW = this.rPreW + 1 === this.rPreN ? 0 : this.rPreW + 1;
        for (let a = 0; a < 2; a++) { const b = this.apB[a], n = this.apN[a], q = this.apP[a], bz = b[q], y = -0.6 * x + bz; b[q] = x + 0.6 * y; this.apP[a] = q + 1 === n ? 0 : q + 1; x = y; }
        const o = [0, 0, 0, 0];
        for (let k = 0; k < 4; k++) {
          const n = this.rMax[k], len = this.rBase[k] * rtLen + 14 * Math.sin(this.rPh[k]); this.rPh[k] += 6.283185307 * (0.11 + 0.05 * k) / sr;
          let q = this.rPos[k] - len; while (q < 0) q += n; const i0 = Math.floor(q), f = q - i0, i1 = i0 + 1 >= n ? 0 : i0 + 1; o[k] = this.rBuf[k][i0] * (1 - f) + this.rBuf[k][i1] * f;
        }
        const h0 = 0.5 * (o[0] + o[1] + o[2] + o[3]), h1 = 0.5 * (o[0] - o[1] + o[2] - o[3]), h2 = 0.5 * (o[0] + o[1] - o[2] - o[3]), h3 = 0.5 * (o[0] - o[1] - o[2] + o[3]);
        const mix = [h0, h1, h2, h3];
        for (let k = 0; k < 4; k++) {
          let v = mix[k] * rg[k]; this.rLp[k] += (v - this.rLp[k]) * rLpC; v = this.rLp[k];
          this.rBuf[k][this.rPos[k]] = v + x * 0.5; this.rPos[k] = this.rPos[k] + 1 === this.rMax[k] ? 0 : this.rPos[k] + 1;
        }
        let wl = 0.5 * (o[0] - o[1] + o[2] - o[3]), wr = 0.5 * (o[0] + o[1] - o[2] - o[3]);
        this.rHp[0] += (wl - this.rHp[0]) * hpC; this.rHp[1] += (wr - this.rHp[1]) * hpC; wl -= this.rHp[0]; wr -= this.rHp[1];
        l += wl * revMix * 1.6; r += wr * revMix * 1.6;
      }
      // --- OTT: three bands, each with downward and upward compression, blended with the aligned dry ---
      if (otOn) {
        const B = PawFx.bq, pr = PawFx.lr;
        const split = (x, c) => {
          let lo = B(O.lo1.f1, B(O.lo1.f2, x, c, 1), c, 0), hi = B(O.hi1.f1, B(O.hi1.f2, x, c, 1), c, 0);   // note: stage order uses z slots 0 and 1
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
      inL[i] = l; inR[i] = r;
    }
    // --- lookahead limiter (always on): ceiling -0.3 dBFS, 1.5 ms lookahead, 80 ms release; reports la samples of latency ---
    const C = 0.966, la = this.la;
    for (let i = 0; i < m; i++) {
      const p = this.limPos, l = inL[i], r = inR[i];
      const need = Math.min(1, C / Math.max(Math.abs(l), Math.abs(r), 1e-9));
      this.limL[p] = l; this.limR[p] = r; this.limG[p] = need;
      let mn = 1; for (let k = 0; k < la; k++) { const v = this.limG[k]; if (v < mn) mn = v; }
      this.limSum += mn - this.limMin[p]; this.limMin[p] = mn;
      const box = this.limSum / la;
      this.limOut = box < this.limOut ? box : this.limOut + (box - this.limOut) * this.relC;
      const q = p + 1 === la ? 0 : p + 1;            // oldest sample = the delayed one
      inL[i] = this.limL[q] * this.limOut; inR[i] = this.limR[q] * this.limOut;
      this.limPos = q;
    }
  }
}
class PawEngine {
  constructor(sr) {
    this.sr = sr;
    this.P = {};               // target params
    this.S = {};               // smoothed params
    this.smoothKeys = ['pmFenv','pmOscB','lfoAmt','aPW','bPW','mixA','mixB','mixN','cutoff','res','envAmt','kbd','volume','uniDetune','uniSpread','drift','aFine','bFine','pwmA','pwmB'];
    this.defaults = {
      pmFenv:0, pmOscB:0, pmDestA:1, pmDestF:0, vmode:0,
      lfoRate:0.36, lfoAmt:0.0, lfoShape:1, lfoFreq:1, lfoPW:1, lfoFilt:0, lfoMode:0,
      glide:0, drift:0.3, uniVoices:6, uniDetune:0.32, uniSpread:0.7, layers:1, layerOct:0, layerSub:0,
      arp:0, seq:0, hold:0, arpMode:2, arpOct:2, arpGate:0.62, arpRate:2, bpm:128,
      aFreq:0, aPW:0.5, pwmA:0, pwmB:0, aSaw:1, aTri:0, aPulse:0, sync:0, aOct:0, aFine:0,
      bFreq:0, bPW:0.38, bSaw:0, bTri:0, bPulse:1, bKbd:1, bFine:0.07, bOct:0,
      mixA:0.62, mixB:0.5, mixN:0,
      cutoff:0.58, res:0.3, envAmt:0.36, kbd:0.5,
      fA:0.3, fD:0.52, fS:0.35, fR:0.5, aA:0.18, aD:0.45, aS:0.75, aR:0.58,
      volume:0.7, trim:0, poly:32, tune:0, velSens:0.55, os:4,
      drive:0, choMix:0, choRate:0.35, choDepth:0.5, dlyMix:0, dlyDiv:1, dlyFb:0.35, dlyTone:0.6, revMix:0, revSize:0.55, revDamp:0.4, revPre:0.1, revLow:0.3, ottAmt:0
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
      lA:new Float64Array(3), lB:new Float64Array(3), tA:new Float64Array(3), tB:new Float64Array(3), fade:1, fadeStep:0, steal:false, det:0, pan:0, dr:0, drT:0, dRnd:0, cutRnd:0, uni:false, g:0 };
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
    if (this.P.lfoMode === 2) { this.lfoPh = 0; }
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
      v.s1 = v.s2 = v.s3 = v.s4 = 0; v.fe = 0; v.ae = 0; v.triA = 0; v.triB = 0;
      v.pA = this.rand(); v.pB = this.rand(); for (let l = 0; l < 3; l++) { v.lA[l] = (v.pA * (l + 2) * 0.6180339 + 0.37 * (l + 1)) % 1; v.lB[l] = (v.pB * (l + 2) * 0.7548777 + 0.29 * (l + 1)) % 1; v.tA[l] = 0; v.tB[l] = 0; }
      v.cutRnd = (this.rand() - 0.5) * 0.6; v.dRnd = this.rand() * 6.28;
      v.tolA = this.rand() - 0.5; v.tolB = this.rand() - 0.5; v.tolT = this.rand() - 0.5; v.jit = 0; v.lpA = 0; v.lpB = 0;
      v.fade = 1; v.steal = false; v.on = true; v.onT = 0;
    }
    v.note = note; v.key = key; v.target = note; v.vel = vel; v.det = det; v.pan = pan; v.g = gain;
    v.gate = true; v.fst = 0; v.ast = 0; v.age = ++this.age; v.uni = false; v.mono = false;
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
    const ph = this.lfoPh; let lo;
    switch (P.lfoShape) {
      case 0: lo = Math.sin(6.283185307 * ph); break;
      case 1: lo = 1 - 4 * Math.abs(ph - 0.5); break;
      case 2: lo = 2 * ph - 1; break;
      case 3: lo = 1 - 2 * ph; break;
      case 4: lo = ph < 0.5 ? 1 : -1; break;
      default: lo = this.lfoSH;
    }
    this.lfoSmooth += (lo - this.lfoSmooth) * (1 - Math.exp(-m / (0.004 * sr)));
    const lfo = this.lfoSmooth * S.lfoAmt;
    const lfoPitch = P.lfoFreq ? lfo * 2.0 : 0, lfoPW = P.lfoPW ? lfo * 0.42 : 0, lfoCut = P.lfoFilt ? lfo * 36 : 0;
    const ec = t => 1 - Math.exp(-4.6 / (Math.max(t, 0.001) * sr));
    const fAc = 1 - Math.exp(-1.25 / (this.tms(P.fA) * sr)), fDc = ec(this.tms(P.fD)), fRc = ec(this.tms(P.fR));
    const aAc = 1 - Math.exp(-1.25 / (this.tms(P.aA) * sr)), aDc = ec(this.tms(P.aD)), aRc = ec(Math.max(0.003, this.tms(P.aR)));
    const glideC = P.glide < 0.001 ? 1 : 1 - Math.exp(-4.6 * m / ((0.002 + 2.5 * P.glide * P.glide) * sr));
    const tune = P.tune / 100;
    const aSaw = P.aSaw, aTri = P.aTri, aPul = P.aPulse, bSaw = P.bSaw, bTri = P.bTri, bPul = P.bPulse, sync = P.sync;
    const aOn = aSaw + aTri + aPul, bOn = bSaw + bTri + bPul;
    const aNorm = aOn ? 1 / Math.sqrt(aOn) : 0, bNorm = bOn ? 1 / Math.sqrt(bOn) : 0;
    const cutBase = 20 * Math.pow(1000, S.cutoff);
    const k = 4.05 * Math.pow(S.res, 1.15), comp = 1 + k * 0.42;
    const fmax = Math.min(24000, fsOS * 0.22);
    const pmDestA = P.pmDestA, pmDestF = P.pmDestF, pmB = pmDestA ? S.pmOscB * 30 / 12 : 0, pmBF = pmDestF ? S.pmOscB * 2 : 0;
    const mixA = S.mixA, mixB = S.mixB, mixN = S.mixN * 0.6;
    const piOS = Math.PI / fsOS, velS = P.velSens, kSlew = 1 - Math.exp(-2 * Math.PI * 16000 / fsOS);
    // oscillator layers: extra detuned / octave copies of both oscillators inside every voice (cheap, one filter per voice).
    // Layer gains glide in and out (10 ms) so changing LAYERS never clicks.
    const NLt = Math.min(3, Math.max(0, Math.round(P.layers) - 1));
    const lr = this.lr || (this.lr = new Float64Array(3)), lg = this.lg || (this.lg = new Float64Array(3)), lw = this.lw || (this.lw = new Float64Array(3));
    const dc = 4 + S.uniDetune * 36, ex = [];
    if (P.layerOct) ex.push(1200 + dc * 0.5);
    if (P.layerSub) ex.push(-1200 - dc * 0.5);
    ex.push(dc, -dc, dc * 2);
    let NL = 0, w2s = 0;
    for (let l = 0; l < 3; l++) {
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
      const base = v.pitch + tune + drift + uniDet + lfoPitch;
      const pAst = base + P.aFreq + 12 * P.aOct + S.aFine + v.tolA * S.drift * 0.05;
      const pBst = (P.bKbd ? base : 24 + tune + lfoPitch) + P.bFreq + 12 * P.bOct + S.bFine + v.tolB * S.drift * 0.05;
      const fA0 = 440 * exp2((pAst - 69) / 12) / fsOS;
      const dtB = Math.min(0.45, 440 * exp2((pBst - 69) / 12) / fsOS);
      const pwA = Math.min(0.95, Math.max(0.05, S.aPW + lfoPW + S.pwmA * 0.42 * this.lfoSmooth)), pwB = Math.min(0.95, Math.max(0.05, S.bPW + lfoPW + S.pwmB * 0.42 * this.lfoSmooth));
      const kt = S.kbd * (v.pitch - 60);
      const ampBase = (1 - velS + velS * v.vel) * v.g * 0.42;
      let gl = 1, gr = 1;
      if (v.pan !== 0 && S.uniSpread > 0.001) { const a = (v.pan * S.uniSpread + 1) * 0.785398; gl = Math.cos(a) * 1.4142; gr = Math.sin(a) * 1.4142; stereo = true; }
      const lA = v.lA, lB = v.lB, tA = v.tA, tB = v.tB;
      const lrv = this.lrv || (this.lrv = new Float64Array(3)), wd = 1.5 + 4 * S.uniDetune;
      for (let l = 0; l < NL; l++) lrv[l] = lr[l] * exp2(wd * Math.sin(v.dRnd * 0.35 + l * 2.1 + vi * 0.9) / 1200);
      let aPend = v.aPend || 0, lpA = v.lpA || 0, lpB = v.lpB || 0;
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
        const cutSt = S.envAmt * 72 * fe + kt + lfoCut + v.cutRnd + (pmDestF ? S.pmFenv * 48 * fe : 0);
        let fcB = cutBase * exp2(cutSt / 12);
        const pmA = pmDestA ? S.pmFenv * 4 * fe : 0;  // octaves
        let onG = 1; if (onT < onN) { const q = onT / onN; onG = q * q * (3 - 2 * q); onT++; }
        const ampG = ae * ampBase * fade * onG;
        const fA1 = fA0 * exp2(pmA);
        for (let o = 0; o < OS; o++) {
          pb += dtB; let wrapB = false; if (pb >= 1) { pb -= 1; wrapB = true; }
          let bo = 0;
          if (bSaw) bo += 2 * pb - 1 - blep(pb, dtB);
          if (bPul) bo += (pb < pwB ? 1 : -1) + blep(pb, dtB) - blep(frac(pb - pwB + 1), dtB);
          if (bTri) { tb = tb * 0.9995 + ((pb < 0.5 ? 1 : -1) + blep(pb, dtB) - blep(frac(pb + 0.5), dtB)) * 4 * dtB; bo += tb; }
          if (NL) for (let l = 0; l < NL; l++) {
            const dl = Math.min(0.45, dtB * lrv[l]); let p = lB[l] + dl; if (p >= 1) p -= 1; lB[l] = p; let w = 0;
            if (bSaw) w += 2 * p - 1 - blep(p, dl);
            if (bPul) w += (p < pwB ? 1 : -1) + blep(p, dl) - blep(frac(p - pwB + 1), dl);
            if (bTri) { const t = tB[l] * 0.9995 + ((p < 0.5 ? 1 : -1) + blep(p, dl) - blep(frac(p + 0.5), dl)) * 4 * dl; tB[l] = t; w += t; }
            bo += w * lw[l];
          }
          bo *= bNorm * lNorm; lpB += (bo - lpB) * kSlew; bo = lpB;
          let dtA = pmB !== 0 ? fA1 * exp2(pmB * bPrev) : fA1; if (dtA > 0.45) dtA = 0.45;
          const paPrev = pa;
          pa += dtA;
          let ao = 0, prevCorr = 0;
          if (sync && wrapB) {
            // hard sync with a band-limited reset: event d samples ago, jump smoothed over the two nearest samples
            const d = pb / dtB, paE = frac(paPrev + dtA * (1 - d)), r1 = -(1 - d) * (1 - d) * 0.5, r0 = d * d * 0.5;
            pa = dtA * d;
            if (aSaw) { const h = -2 * paE; ao += 2 * pa - 1 + h * r1; prevCorr += h * r0; }
            if (aPul) { const h = 1 - (paE < pwA ? 1 : -1); ao += (pa < pwA ? 1 : -1) + h * r1; prevCorr += h * r0; }
            if (aTri) { ta = ta * 0.9995 + (pa < 0.5 ? 1 : -1) * 4 * dtA; ao += ta; }
          } else {
            if (pa >= 1) pa -= Math.floor(pa);
            if (aSaw) ao += 2 * pa - 1 - blep(pa, dtA);
            if (aPul) ao += (pa < pwA ? 1 : -1) + blep(pa, dtA) - blep(frac(pa - pwA + 1), dtA);
            if (aTri) { ta = ta * 0.9995 + ((pa < 0.5 ? 1 : -1) + blep(pa, dtA) - blep(frac(pa + 0.5), dtA)) * 4 * dtA; ao += ta; }
          }
          // one-sample delay so the sync correction can reach the sample before the reset
          const aOut = (aPend + prevCorr) * aNorm; aPend = ao; ao = aOut;
          if (NL && !sync) {
            let sumL = 0;
            for (let l = 0; l < NL; l++) {
              const dl = Math.min(0.45, dtA * lrv[l]); let p = lA[l] + dl; if (p >= 1) p -= 1; lA[l] = p; let w = 0;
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
      v.s1 = s1; v.s2 = s2; v.s3 = s3; v.s4 = s4; v.pA = pa; v.pB = pb; v.triA = ta; v.triB = tb; v.bLast = bPrev; v.aPend = aPend; v.lpA = lpA; v.lpB = lpB;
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
