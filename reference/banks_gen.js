// Pawphet-800 factory sound families (banks A, B, C, D, F). AI-written starting points from the recipe notes
// (studio87musicstuff recipes, SupurrSaw recipe comments, hard dance and synthwave notes). NOT heard by ear.
// Every family builds several named sounds with real differences (ratio, envelope, voicing, FX), not copies.
// Entry: [name, category, demo, overrides, genre]. trim is set later by tools/build_banks.js.
const m = (...o) => Object.assign({}, ...o);
const mx = (...slots) => { const o = {}; slots.forEach((s, i) => { o['m' + (i + 1) + 's'] = s[0]; o['m' + (i + 1) + 'd'] = s[1]; o['m' + (i + 1) + 'a'] = s[2]; }); return o; };
// matrix ids: sources 1 LFO1 2 LFO2 3 FENV 4 AENV 5 MENV 6 VEL 7 WHEEL 8 KEY 9 AT 10 RND
// destinations 1 PITCH 2 PITCH A 3 PITCH B 4 PWA 5 PWB 6 CUT 7 RES 8 FM B 9 FM A 10 LVL A 11 LVL B 12 NOISE 13 AMP 14 PAN 15 LFO1 AMT 16 ENV AMT
const VIB = mx([7, 1, 0.03]);                         // mod wheel vibrato via LFO1 handled by caller
const FM = { aSaw: 0, aTri: 1, bSaw: 0, bTri: 1, cutoff: 1, envAmt: 0, res: 0, mixB: 0, mixA: 0.8 };
const out = { A: [], B: [], C: [], D: [], F: [] };
const add = (bk, name, cat, demo, ov, genre = '') => out[bk].push([name, cat, demo, ov, genre]);

// ===================== B: FM & BELLS =====================
{
  // FM bells: carrier triangle, modulator B at a ratio, index fades with the filter envelope (FM ENV on)
  const ratios = [['Octave', 12, 0], ['Fifth', 19, 0], ['Double', 24, 0], ['Major', 4, 1], ['Sixfold', 7, 1], ['Odd', 6, 0], ['Clang', 11, 0], ['Sharp', 13, 0]];
  const bodies = [['Bell', 0.55, 0.62, 0.65, 0.3], ['Chime', 0.45, 0.5, 0.55, 0.2], ['Glass', 0.3, 0.45, 0.7, 0.35], ['Mallet', 0.6, 0.32, 0.3, 0.12]];
  ratios.forEach(([rn, st, oc], i) => bodies.forEach(([bn, idx, fd, ad, rv], j) => {
    if ((i + j) % 2) return;                          // half the grid: 16 sounds
    add('B', `${rn} ${bn}`, 'KEYS', 'keys', m(FM, { bFreq: st, bOct: oc, pmOscB: idx, pmDestM: 1, fA: 0, fD: fd, fS: 0, aD: ad, aS: 0, aR: ad, revMix: rv, revSize: 0.65, drift: 0.1 }, mx([6, 8, 0.25])));
  }));
  // tine and FM electric pianos: low index, velocity adds bark
  [['Tine Velvet', 24, 0.18, 0.55], ['Tine Bark', 24, 0.32, 0.45], ['Mellow Tine', 12, 0.14, 0.6], ['Garage Keys', 12, 0.24, 0.5], ['Glassy Tine Cat', 19, 0.16, 0.58], ['Reedy Whisk', 12, 0.3, 0.4]].forEach(([n, st, idx, d], i) =>
    add('B', n, 'KEYS', 'keys', m(FM, { bFreq: st, pmOscB: idx, pmDestM: 1, fD: d - 0.1, fS: 0.15, aD: d, aS: 0.25, aR: 0.42, choMix: 0.3 + 0.05 * i, revMix: 0.12, lfoShape: 0, lfoRate: 0.45, lfoAmt: 0.06, lfoFreq: 1 }, mx([6, 8, 0.4], [6, 13, 0.3]))));
  // FM organs: no decay, low index, two drawbar-like ratios
  [['Drawbar Purr', 12, 0.12], ['Cheesy Organ', 19, 0.18], ['Gospel Paw', 12, 0.25], ['Fifth Organ', 7, 0.1], ['Plastic Organ', 24, 0.3]].forEach(([n, st, idx]) =>
    add('B', n, 'KEYS', 'chords', m(FM, { bFreq: st, pmOscB: idx, aA: 0.05, aS: 1, aR: 0.25, lfoShape: 0, lfoRate: 0.62, lfoAmt: 0.08, lfoFreq: 1, choMix: 0.35, revMix: 0.1 })));
  // cross FM metals: both directions, odd intervals
  [['Iron Cat', 6, 0.4, 0.3], ['Gamelan Paw', 11, 0.35, 0.25], ['Spring Hit', 17, 0.5, 0.35], ['Anvil Tap', 5, 0.55, 0.45], ['Temple Gong', 3, 0.45, 0.4], ['Rusty Wire', 13, 0.3, 0.5]].forEach(([n, st, b, a], i) =>
    add('B', n, 'KEYS', 'keys', m(FM, { mixB: 0.2, bFreq: st, pmOscB: b, pmOscA: a, pmDestM: 1, fD: 0.6 + 0.04 * i, fS: 0.05, aD: 0.72, aS: 0, aR: 0.75, revMix: 0.3, revSize: 0.75 })));
  // FM plucks
  [['Crystal Tick', 24, 0.35], ['Water Drop', 31, 0.3], ['Kalimba Kit', 28, 0.22], ['Pizz Bell', 19, 0.4], ['Koto Claw', 12, 0.45], ['Harp Glint', 24, 0.25], ['Celesta Mew', 36, 0.2], ['Xylo Paw', 21, 0.35]].forEach(([n, st, idx], i) =>
    add('B', n, 'PLUCK', 'pluck', m(FM, { bFreq: Math.min(24, st), bOct: st > 24 ? 1 : 0, pmOscB: idx, pmDestM: 1, fD: 0.3, fS: 0, aD: 0.38 + 0.02 * i, aS: 0, aR: 0.35, dlyMix: 0.18, dlyDiv: 2, revMix: 0.2 }, mx([6, 8, 0.3]))));
  // FM basses
  [['FM Knock Bass', 12, 0.5], ['FM Rubber Sub', 0, 0.3], ['Slap Kitty', 12, 0.65], ['FM Wood Bass', 24, 0.35], ['Donk Pop', 19, 0.55], ['Talking FM', 7, 0.45]].forEach(([n, st, idx], i) =>
    add('B', n, 'BASS', 'bass', m(FM, { mixA: 0.9, aOct: -1, bFreq: st, pmOscB: idx, pmDestM: 1, fD: 0.22 + 0.02 * i, fS: 0.1, aD: 0.35, aS: 0.6, aR: 0.1, vmode: 1 }, i === 5 ? mx([2, 8, 0.4]) : {})));
  // FM leads and digital pads (LFO 2 moves the FM)
  [['FM Flute Cat', 12, 0.15, 0], ['Brass FM Lead', 0, 0.35, 1], ['Hollow FM', 19, 0.25, 0], ['Sitar Whisker', 13, 0.35, 1]].forEach(([n, st, idx, saw]) =>
    add('B', n, 'LEAD', 'lead', m(FM, { aSaw: saw, aTri: 1 - saw, bFreq: st, pmOscB: idx, vmode: 2, glide: 0.08, aA: 0.04, aS: 1, aR: 0.3, lfoShape: 0, lfoRate: 0.55, lfoAmt: 0.06, lfoFreq: 1, dlyMix: 0.2, dlyDiv: 3, revMix: 0.2 }, mx([5, 8, 0.4], [7, 15, 1]), { meD: 0.4 })));
  [['Digital Haze', 19, 0.2], ['Moving Glass Pad', 24, 0.18], ['Frozen Lake', 12, 0.25], ['Prism Pad', 7, 0.22], ['Silver Fog', 28, 0.15], ['Satellite Choir', 12, 0.3]].forEach(([n, st, idx], i) =>
    add('B', n, 'PADS', 'chords', m(FM, { bFreq: Math.min(24, st), bOct: st > 24 ? 1 : 0, bFine: 0.04, pmOscB: idx, aA: 0.6, aD: 0.6, aS: 0.9, aR: 0.75, lfo2Rate: 0.2 + 0.03 * i, lfo2Shape: i % 2, choMix: 0.4, revMix: 0.35, revSize: 0.8 }, mx([2, 8, 0.25], [1, 14, 0.2]), { lfoShape: 0, lfoRate: 0.3 })));
  // FM brass and stabs
  [['FM Horn Section', 0, 0.3], ['Digi Stab', 12, 0.45], ['Bright FM Brass', 0, 0.45], ['House Organ Stab', 12, 0.35]].forEach(([n, st, idx], i) =>
    add('B', n, i % 2 ? 'CHORD' : 'BRASS', i % 2 ? 'stab' : 'brass', m(FM, { aSaw: 1, aTri: 0, bFreq: st, pmOscB: idx, pmDestM: 1, cutoff: 0.68, envAmt: 0.35, fA: i % 2 ? 0 : 0.15, fD: 0.4, fS: i % 2 ? 0 : 0.35, aA: i % 2 ? 0 : 0.1, aD: 0.45, aS: i % 2 ? 0.1 : 0.85, aR: 0.25, choMix: 0.25, revMix: 0.15 })));
  // velocity bells, wheel bells, aftertouch
  [['Touch Bell', 19, 0.2], ['Wheel Shimmer', 24, 0.1], ['Pressure Chime', 12, 0.15]].forEach(([n, st, idx], i) =>
    add('B', n, 'KEYS', 'keys', m(FM, { bFreq: st, pmOscB: idx, pmDestM: 1, fD: 0.6, fS: 0.1, aD: 0.7, aS: 0.1, aR: 0.65, revMix: 0.3 }, mx([[6, 7, 9][i], 8, 0.6]))));
}

// ===================== A: CLASSIC poly =====================
{
  const P = (n, c, d, o) => add('A', n, c, d, o);
  // strings and ensembles
  [['Silk Ensemble', 0.6, 0.1], ['Dusty Strings', 0.5, 0.14], ['Bright Bow', 0.7, 0.08], ['Cinema Strings', 0.55, 0.12], ['Soft Viola', 0.45, 0.06], ['Disco Strings', 0.66, 0.1]].forEach(([n, cut, fine], i) =>
    P(n, 'STRINGS', 'chords', { layers: i % 2 ? 3 : 2, uniDetune: 0.25, bFine: fine, cutoff: cut, res: 0.1, envAmt: 0.1, aA: 0.5 + 0.03 * i, aD: 0.6, aS: 0.9, aR: 0.65, lfoShape: 0, lfoRate: 0.42, lfoAmt: 0.08, lfoFreq: 1, choMix: 0.45, revMix: 0.25 }));
  // brass
  [['Poly Brass', 0.36, 0.6, 0.25], ['Soft Horns', 0.3, 0.5, 0.35], ['Bright Brass', 0.44, 0.7, 0.15], ['Fanfare Cat', 0.4, 0.65, 0.1], ['Mellow Brass', 0.28, 0.45, 0.3]].forEach(([n, cut, env, fa], i) =>
    P(n, 'BRASS', 'brass', { aSaw: 1, bSaw: 1, bFine: 0.08, cutoff: cut, res: 0.12, envAmt: env, fA: fa, fD: 0.5, fS: 0.45, fR: 0.45, aA: fa * 0.8, aD: 0.5, aS: 0.9, aR: 0.4, drift: 0.4, choMix: 0.2, revMix: 0.15 }));
  // pads
  [['Warm Blanket', 0.4, 0, 0.12], ['PWM Haze', 0.5, 1, 0.08], ['Dark Nebula', 0.28, 0, 0.16], ['Filter Sweep Pad', 0.3, 1, 0.1], ['Wide Cloud', 0.55, 0, 0.2], ['Hollow Pad', 0.45, 1, 0.05], ['Breath Pad', 0.4, 0, 0.1], ['Slow Dawn', 0.35, 0, 0.12]].forEach(([n, cut, pw, fine], i) =>
    P(n, 'PADS', 'chords', m({ aSaw: pw ? 0 : 1, aPulse: pw, aPW: 0.35, bSaw: pw ? 0 : 1, bPulse: pw, bPW: 0.6, bFine: fine, cutoff: cut, res: 0.2, envAmt: i === 3 ? 0.5 : 0.12, fA: i === 3 ? 0.8 : 0.4, fD: 0.7, fS: 0.5, aA: 0.6, aD: 0.6, aS: 0.9, aR: 0.78, pwmA: pw * 0.5, pwmB: pw * 0.4, lfoShape: 0, lfoRate: 0.25, mixN: i === 6 ? 0.25 : 0, choMix: 0.4, revMix: 0.35, revSize: 0.8 }, i === 7 ? mx([5, 6, 0.4]) : {}, { meA: 0.8, meD: 0.8, meS: 0.6 })));
  // keys and organs
  [['Poly Piano Cat', 0.5], ['Electric Purr Keys', 0.42], ['Clav Claw', 0.6], ['Harpsi Kit', 0.66], ['Vintage Keys', 0.45]].forEach(([n, cut], i) =>
    P(n, 'KEYS', 'keys', m({ aSaw: i === 2 ? 0 : 1, aPulse: i === 2 ? 1 : 0, aPW: 0.2, bPulse: 1, bSaw: 0, bPW: 0.3, bFreq: 12, mixB: 0.3, cutoff: cut, res: 0.12, envAmt: 0.45, fD: 0.42, fS: 0.1, aD: 0.55, aS: 0.2, aR: 0.35, choMix: 0.2, revMix: 0.12 }, mx([6, 6, 0.3]))));
  [['Combo Organ', 1], ['Church Mouse', 0], ['Rock Organ', 1], ['Pulse Organ', 0]].forEach(([n, perc], i) =>
    P(n, 'KEYS', 'chords', m({ aSaw: 0, aPulse: 1, aPW: 0.5, bPulse: 1, bSaw: 0, bPW: 0.5, bFreq: [12, 19, 12, 7][i], mixB: 0.45, cutoff: 0.7, res: 0.05, envAmt: perc ? 0.2 : 0, fD: 0.2, fS: 0.6, aA: 0.02, aS: 1, aR: 0.2, lfoShape: 0, lfoRate: 0.65, lfoAmt: 0.06, lfoFreq: 1, choMix: 0.4, drive: i === 2 ? 0.3 : 0 })));
  // leads
  [['Sync Sweep', 7], ['Pro Lead', 0], ['Soft Square Lead', 0], ['Saw Lead Classic', 0], ['Whistle Cat', 0], ['Screaming Sync', 12]].forEach(([n, bf], i) =>
    P(n, 'LEAD', 'lead', m({ vmode: 2, glide: 0.06, aSaw: i === 2 || i === 4 ? 0 : 1, aPulse: i === 2 ? 1 : 0, aTri: i === 4 ? 1 : 0, bSaw: 1, bFreq: bf, sync: bf ? 1 : 0, pmFenv: bf ? 0.45 : 0, pmDestA: 1, mixB: bf ? 0.6 : 0.3, cutoff: i === 4 ? 0.9 : 0.62, res: i === 4 ? 0 : 0.2, envAmt: 0.25, fD: 0.45, fS: 0.5, aS: 1, aR: 0.3, lfoShape: 0, lfoRate: 0.55, dlyMix: 0.2, dlyDiv: 3, revMix: 0.18 }, mx([7, 15, 1]))));
  // plucks and stabs
  [['Square Pluck', 1], ['Saw Pluck', 0], ['Pulse Pick', 1], ['Soft Pop', 0], ['Pinch Pluck', 1]].forEach(([n, sq], i) =>
    P(n, 'PLUCK', 'pluck', { aSaw: sq ? 0 : 1, aPulse: sq, aPW: 0.3, bSaw: 1, bFine: 0.08, cutoff: 0.25 + 0.04 * i, res: 0.25, envAmt: 0.55, fD: 0.3, fS: 0, aD: 0.4, aS: 0, aR: 0.3, dlyMix: 0.2, dlyDiv: 3, revMix: 0.15 }));
  [['Poly Stab', 0], ['Chord Hit', 1], ['Funk Stab', 0], ['Detroit Chord', 1]].forEach(([n, pul], i) =>
    P(n, 'CHORD', 'stab', { vmode: i % 2 ? 5 : 0, aSaw: 1, bPulse: pul, bSaw: 1 - pul, bPW: 0.4, cutoff: 0.48, res: 0.2, envAmt: 0.45, fD: 0.3, fS: 0.05, aD: 0.35, aS: 0.1, aR: 0.25, revMix: 0.15 }));
  // basses
  [['Poly Saw Bass', 0], ['Rubber Pulse Bass', 1], ['Fat Low Cat', 0], ['Bouncy Pulse Bass', 1], ['Classic Sync Bass', 0]].forEach(([n, pul], i) =>
    P(n, 'BASS', 'bass', { vmode: 1, aOct: -1, bOct: -1, aSaw: 1 - pul, aPulse: pul, aPW: 0.35, bSaw: 1, bFine: 0.08, sync: i === 4 ? 1 : 0, bFreq: i === 4 ? 9 : 0, pmFenv: i === 4 ? 0.3 : 0, cutoff: 0.3, res: 0.3, envAmt: 0.45, fD: 0.3, fS: 0.2, aD: 0.4, aS: 0.8, aR: 0.12, glide: i === 3 ? 0.06 : 0 }));
  // effects
  [['Wind Tunnel'], ['Ocean Noise'], ['Laser Pew'], ['Bubble Cat']].forEach(([n], i) =>
    P(n, 'FX', i < 2 ? 'chords' : 'lead', m(i < 2 ? { mixA: 0, mixB: 0, mixN: 0.8, cutoff: 0.4, res: 0.6, lfoShape: [1, 0][i], lfoRate: 0.15, lfoAmt: 0.6, lfoFilt: 1, aA: 0.6, aS: 1, aR: 0.8, revMix: 0.4 } :
      { aSaw: 1, mixB: 0, cutoff: 0.6, res: 0.6, aD: 0.4, aS: 0, aR: 0.2, meD: 0.25, revMix: 0.2 }, i === 2 ? mx([5, 1, 0.8]) : i === 3 ? mx([5, 6, 0.6], [5, 1, -0.2]) : {})));
}

// ===================== C: TRANCE & HANDS UP =====================
{
  const G = ['TRANCE', 'HANDS UP', 'TRANCE', 'UPLIFTING'];
  // supersaw leads (layers + stack), varied voicing
  [['Anthem Saw', 8, 0.3, 1, 0], ['Euphoria Saw', 6, 0.35, 1, 1], ['Mainroom Kitty', 8, 0.4, 0, 0], ['Hyper Hands', 8, 0.28, 1, 1], ['Velvet Supersaw', 6, 0.22, 0, 0], ['Dawn Patrol Lead', 8, 0.32, 1, 0],
   ['Skyline Saw', 4, 0.3, 1, 0], ['Fast Lane Lead', 6, 0.38, 0, 1], ['Rainbow Rider', 8, 0.3, 1, 1], ['Big Tent Lead', 8, 0.45, 1, 0]].forEach(([n, v, det, oct, pul], i) =>
    add('C', n, 'LEAD', 'lead', m({ layers: 3, layerOct: oct, vmode: 4, uniVoices: v, uniDetune: det, uniSpread: 1, aSaw: 1, bSaw: 1 - pul, bPulse: pul, bPW: 0.35, bOct: 1, mixB: 0.3, cutoff: 0.74 + 0.01 * i, res: 0.08, envAmt: 0.12, fD: 0.45, fS: 0.4, aA: 0.02, aS: 1, aR: 0.35 + 0.02 * i, choMix: 0.15, dlyMix: 0.22, dlyDiv: 3, dlyType: 2, revMix: 0.25, revSize: 0.7 }, mx([7, 15, 1], [6, 6, 0.2])), G[i % 4]));
  // plucks
  [['Dream Pluck 2', 0.3], ['Uplift Pluck', 0.36], ['Prog Pluck', 0.26], ['Glass Pluck Trance', 0.4], ['Ibiza Pluck', 0.33], ['Pluck Sunrise', 0.29], ['Tech Pluck', 0.22], ['Ping Pluck', 0.35]].forEach(([n, cut], i) =>
    add('C', n, 'PLUCK', i % 3 === 0 ? 'arp' : 'pluck', m({ layers: i % 2 ? 2 : 1, aSaw: i % 3 ? 1 : 0, aTri: i % 3 ? 0 : 1, bPulse: 1, bSaw: 0, bPW: 0.2, bFreq: 12, mixB: 0.35, cutoff: cut, res: 0.15, envAmt: 0.5, fD: 0.36, fS: 0, aD: 0.42, aS: 0, aR: 0.38, dlyMix: 0.3, dlyDiv: i % 2 ? 2 : 3, dlyType: 2, revMix: 0.28, revSize: 0.7 }, mx([6, 6, 0.3])), G[i % 4]));
  // gate pads, chords and stabs
  [['Gated Heaven', 0.78], ['Trance Gate Pad', 0.72], ['Pulse Gate', 0.84], ['Choppy Strings', 0.8]].forEach(([n, rate], i) =>
    add('C', n, 'PADS', 'chords', m({ layers: 3, vmode: 4, uniVoices: 4, uniDetune: 0.3, uniSpread: 0.9, cutoff: 0.55, res: 0.12, aA: 0.2, aS: 1, aR: 0.5, lfo2Shape: 4, lfo2Mode: 1, lfo2Rate: rate, choMix: 0.25, revMix: 0.3 }, mx([2, 13, -0.9], [2, 6, 0.2])), 'TRANCE'));
  [['Chord Lift', 0], ['Hands Stab', 1], ['Euro Chord', 0], ['Rave Chord Box', 1], ['Saw Chord Pump', 0], ['Hoover Chord', 1]].forEach(([n, ch], i) =>
    add('C', n, 'CHORD', 'stab', m({ vmode: ch ? 5 : 0, layers: 2, aSaw: 1, bSaw: i === 5 ? 0 : 1, bPulse: i === 5 ? 1 : 0, bPW: 0.25, bFreq: 12, mixB: 0.35, cutoff: 0.56, res: 0.15, envAmt: 0.35, fD: 0.3, fS: 0.15, aD: 0.4, aS: 0.2, aR: 0.3, dlyMix: 0.15, dlyDiv: 3, revMix: 0.2 }, i === 4 ? mx([2, 13, -0.6]) : {}, i === 4 ? { lfo2Shape: 3, lfo2Mode: 1, lfo2Rate: 0.5 } : {}), 'HANDS UP'));
  // arps and sequences
  [['Arp Runner', 0.4], ['Rolling Gold', 0.35], ['Psy Ticker', 0.3], ['Spiral Arp', 0.45], ['Offbeat Arp', 0.38]].forEach(([n, cut], i) =>
    add('C', n, 'PLUCK', 'arp', { aSaw: 1, bPulse: 1, bSaw: 0, bPW: 0.3, bFine: 0.06, cutoff: cut, res: 0.35, envAmt: 0.45, fD: 0.24, fS: 0, aD: 0.24, aS: 0, aR: 0.15, dlyMix: 0.3, dlyDiv: 3, dlyType: 2, revMix: 0.15 }, i === 2 ? 'PSYTRANCE' : 'TRANCE'));
  // pads and atmospheres
  [['Breakdown Pad', 0.45], ['Euphoric Air', 0.55], ['Uplift Choir', 0.5], ['Sunset Pad Trance', 0.42], ['Heaven Strings', 0.6]].forEach(([n, cut], i) =>
    add('C', n, i === 4 ? 'STRINGS' : 'PADS', 'chords', m({ layers: 3, vmode: 4, uniVoices: 4, uniDetune: 0.28, uniSpread: 1, aSaw: i === 2 ? 0 : 1, aPulse: i === 2 ? 1 : 0, aPW: 0.35, cutoff: cut, res: 0.12, envAmt: 0.15, fA: 0.5, aA: 0.6, aD: 0.6, aS: 0.9, aR: 0.8, lfoShape: 0, lfoRate: 0.3, choMix: 0.4, revMix: 0.4, revSize: 0.85 }, mx([2, 6, 0.08])), 'TRANCE'));
  // basses
  [['Rolling Trance Bass', 0], ['Offbeat Saw Bass', 0], ['Psy Roll', 1], ['Uplift Bass', 0], ['Pump Bass', 0]].forEach(([n, psy], i) =>
    add('C', n, 'BASS', 'bass', m({ vmode: 1, aOct: -1, bOct: -1, aSaw: 1, bPulse: 1, bSaw: 0, mixB: 0.4, cutoff: psy ? 0.22 : 0.3, res: psy ? 0.45 : 0.2, envAmt: psy ? 0.6 : 0.4, fD: psy ? 0.2 : 0.28, fS: 0, aD: 0.3, aS: 0.5, aR: 0.08 }, i === 4 ? m(mx([2, 13, -0.7]), { lfo2Shape: 3, lfo2Mode: 1, lfo2Rate: 0.5 }) : {}), psy ? 'PSYTRANCE' : 'TRANCE'));
  // leads with character
  [['Acid Trance Lead', 1], ['Goa Squelch', 1], ['Vocal Saw', 0], ['Flute Trance', 0], ['Trance Whistle', 0], ['Prog Lead Soft', 0]].forEach(([n, acid], i) =>
    add('C', n, 'LEAD', 'lead', m({ vmode: 2, glide: 0.08, aSaw: i === 3 || i === 4 ? 0 : 1, aTri: i === 3 || i === 4 ? 1 : 0, bSaw: 1, bFine: 0.08, mixB: 0.3, cutoff: acid ? 0.35 : 0.62, res: acid ? 0.7 : 0.15, envAmt: acid ? 0.55 : 0.2, fD: 0.35, fS: acid ? 0.15 : 0.5, aS: 1, aR: 0.25, dlyMix: 0.25, dlyDiv: 3, revMix: 0.2 }, i === 2 ? m(mx([2, 6, 0.25]), { lfo2Rate: 0.35 }) : mx([7, 15, 1])), acid ? 'GOA' : 'TRANCE'));
}

// ===================== D: HARD DANCE =====================
{
  // screamers: sync, pitch drop from the mod env, drive
  [['Raw Screech', 5, 0.55], ['Yell Saw', 7, 0.5], ['Rawstyle Howl', 9, 0.6], ['Feral Screamer', 4, 0.65], ['Kicker Lead', 6, 0.45], ['Scream Machine', 8, 0.7], ['Snarl Sync', 11, 0.55], ['Hard Yoi', 5, 0.4]].forEach(([n, bf, drv], i) =>
    add('D', n, 'LEAD', 'lead', m({ vmode: 2, glide: 0.04, aSaw: 0, aPulse: 1, bSaw: 1, bOct: 1, sync: 1, bFreq: bf, mixB: 0.45, cutoff: 0.72, res: 0.45, envAmt: 0.2, pmFenv: 0.4, pmDestA: 1, fD: 0.35, fS: 0.4, aS: 1, aR: 0.15, drive: drv, meD: 0.3, revMix: 0.15 }, mx([5, 1, 0.25 + 0.02 * i], [7, 6, 0.3])), 'HARDSTYLE'));
  // euphoric and hardcore leads
  [['Euphoric Fire', 8], ['Hard Hands Lead', 6], ['Sky Hammer', 8], ['Freeform Lead', 6], ['UK Hardcore Lead', 4], ['Happy Pound', 6], ['Bounce Lead', 4], ['Sugar Rush Lead', 8]].forEach(([n, v], i) =>
    add('D', n, 'LEAD', 'lead', m({ layers: 3, vmode: 4, uniVoices: v, uniDetune: 0.32, uniSpread: 1, aSaw: 1, bPulse: i % 2, bSaw: 1 - (i % 2), bPW: 0.3, bOct: 1, mixB: 0.35, cutoff: 0.76, res: 0.12, envAmt: 0.15, aS: 1, aR: 0.25, drive: 0.3, glide: i > 3 ? 0.04 : 0, dlyMix: 0.2, dlyDiv: 3, revMix: 0.25 }, mx([7, 15, 1])), i < 4 ? 'HARDSTYLE' : 'HAPPY HC'));
  // hoovers: PWM, pitch dive from the mod env, sub layer
  [['Hoover Dive', 0.25], ['Mental Hoover', 0.35], ['Rave Hoover 2', 0.2], ['Dark Hoover', 0.3], ['Hoover Bass', 0.25], ['Chainsaw Cat', 0.4]].forEach(([n, pw], i) =>
    add('D', n, i === 4 ? 'BASS' : 'LEAD', 'hoover', m({ layers: 4, layerSub: 1, vmode: 4, uniVoices: 6, uniDetune: 0.45, uniSpread: 0.9, aPulse: 1, aSaw: 0, aPW: pw, bSaw: 1, bOct: -1, cutoff: 0.6 + 0.02 * i, res: 0.15, envAmt: 0.1, lfoShape: 0, lfoRate: 0.55, lfoAmt: 0.5, lfoPW: 1, glide: 0.2, aS: 1, aR: 0.35, drive: 0.3, meD: 0.35, choMix: 0.3 }, mx([5, 1, -0.25], [7, 15, 0.5])), 'HAPPY HC'));
  // hard basses
  [['Reverse Bass Tail', 0], ['Pitch Kick Bass', 1], ['Rumble Punch', 0], ['Offbeat Hard Bass', 1], ['Hard Rubber', 0], ['Gabber Bass', 1]].forEach(([n, pd], i) =>
    add('D', n, 'BASS', 'bass', m({ vmode: 1, aOct: -1, bOct: -1, aSaw: 1, bPulse: 1, bSaw: 0, mixB: 0.5, cutoff: 0.33, res: 0.2, envAmt: 0.3, fA: i === 0 ? 0.4 : 0, fD: 0.25, fS: 0.4, aA: i === 0 ? 0.35 : 0, aD: 0.3, aS: 0.9, aR: 0.08, drive: 0.5, meD: 0.18 }, pd ? mx([5, 1, 0.5]) : {}), 'HARDSTYLE'));
  // stabs and chords
  [['Hard Stab', 7], ['Rave Hit', 12], ['Gabber Chord', 7], ['Hardstyle Chord', 0], ['Distorted Stab', 5], ['Cyber Stab Hard', 12]].forEach(([n, bf], i) =>
    add('D', n, 'CHORD', 'stab', { vmode: i % 2 ? 5 : 0, aSaw: 1, bPulse: 1, bSaw: 0, bPW: 0.4, bFreq: bf, mixB: 0.5, cutoff: 0.55, res: 0.25, envAmt: 0.4, fD: 0.22, fS: 0, aD: 0.3, aS: 0, aR: 0.2, drive: 0.5 + 0.05 * i, revMix: 0.18 }, 'HARDSTYLE'));
  // pianos and bells for hardcore
  [['Hardcore Piano 2', 0.55], ['Rave Keys', 0.5], ['Ice Bell Rave', 1], ['Happy Bell', 1]].forEach(([n, cut], i) =>
    add('D', n, 'KEYS', 'keys', i < 2 ? { aPulse: 1, aSaw: 0, aPW: 0.4, bSaw: 1, bFreq: 12, mixB: 0.3, cutoff: cut, res: 0.1, envAmt: 0.45, fD: 0.4, fS: 0.1, aD: 0.5, aS: 0.2, aR: 0.3, choMix: 0.25, revMix: 0.15 } :
      m(FM, { bFreq: 19 + 5 * (i - 2), pmOscB: 0.4, pmDestM: 1, fD: 0.4, fS: 0, aD: 0.5, aS: 0, aR: 0.4, drive: 0.15, dlyMix: 0.2, dlyDiv: 4, revMix: 0.2 }), 'HAPPY HC'));
  // donks and plucks
  [['Klonk', 24], ['Bounce Donk', 19], ['Scouse Donk', 24], ['Organ Donk', 12]].forEach(([n, bf], i) =>
    add('D', n, 'BASS', 'bass', m(FM, { mixA: 0.9, aOct: -1, bFreq: bf, pmOscB: 0.55 + 0.05 * i, pmDestM: 1, fD: 0.18, fS: 0, aD: 0.3, aS: 0.5, aR: 0.1, vmode: 1, drive: 0.35 }), 'HARD HOUSE'));
  [['Makina Pick', 0], ['Bubble Pick', 1], ['Hard Pluck', 0], ['Hyper Pluck', 1]].forEach(([n, up], i) =>
    add('D', n, 'PLUCK', 'pluck', m({ aPulse: 1, aSaw: 0, bSaw: 1, mixB: 0.4, cutoff: 0.32, res: 0.45, envAmt: 0.5, fD: 0.2, fS: 0, aD: 0.25, aS: 0, aR: 0.12, drive: 0.35, meD: 0.12, dlyMix: 0.2, dlyDiv: 4 }, mx([5, 1, up ? -0.25 : 0.15])), i < 2 ? 'MAKINA' : 'HARDSTYLE'));
  // FX
  [['Hard Riser', 0], ['Laser Roll', 1], ['Scream Rise', 0], ['Impact Drop', 1]].forEach(([n, k], i) =>
    add('D', n, 'FX', 'lead', m({ aSaw: 1, mixN: i === 0 ? 0.4 : 0, cutoff: 0.4, res: 0.5, envAmt: 0.5, fA: 0.85, fS: 1, aA: i === 3 ? 0 : 0.6, aS: i === 3 ? 0 : 1, aD: 0.6, aR: 0.5, meA: i === 3 ? 0 : 0.85, meD: 0.6, meS: i === 3 ? 0 : 1, drive: 0.3, revMix: 0.3 }, mx([5, 1, i === 3 ? -0.9 : 0.5], k ? [2, 6, 0.4] : [0, 0, 0]), { lfo2Shape: 3, lfo2Mode: 1, lfo2Rate: 0.7 }), 'HARDSTYLE'));
}

// ===================== F: SYNTHWAVE & CYBER =====================
{
  const S = 'SYNTHWAVE', C = 'CYBERPUNK';
  [['Midnight Brass', 0.35], ['Chrome Horns', 0.4], ['Neon Sunset Brass', 0.32], ['Arcade Brass', 0.45], ['Retro Fanfare', 0.42], ['Highway Brass', 0.3]].forEach(([n, cut], i) =>
    add('F', n, 'BRASS', 'brass', { layers: 2, aSaw: 1, bSaw: 1, bFine: 0.12, cutoff: cut, res: 0.15, envAmt: 0.6, fA: 0.28, fD: 0.55, fS: 0.45, aA: 0.22, aD: 0.5, aS: 0.9, aR: 0.45, drift: 0.45, choMix: 0.35, revMix: 0.25 }, S));
  [['Outrun Pad', 0.42], ['VHS Dream', 0.38], ['Night Drive Pad', 0.45], ['Retro Strings', 0.55], ['Palm Pad', 0.4], ['Hazy Horizon', 0.35], ['Laserdisc Pad', 0.5], ['Coastline Pad', 0.44]].forEach(([n, cut], i) =>
    add('F', n, i === 3 ? 'STRINGS' : 'PADS', 'chords', m({ layers: 2, aSaw: i % 2 ? 0 : 1, aPulse: i % 2, aPW: 0.35, bSaw: 1, bFine: 0.12, cutoff: cut, res: 0.2, envAmt: 0.15, fA: 0.5, aA: 0.6, aD: 0.6, aS: 0.9, aR: 0.8, drift: 0.55, lfoShape: 0, lfoRate: 0.22, pwmA: 0.4 * (i % 2), choMix: 0.5, revMix: 0.4, revSize: 0.8 }, mx([2, 6, 0.1])), S));
  [['Turbo Night Arp', 0.42], ['Neon Arp', 0.38], ['Grid Runner', 0.35], ['Turbo Arp', 0.45], ['Sunset Sequence', 0.4], ['Tape Arp', 0.36]].forEach(([n, cut], i) =>
    add('F', n, 'PLUCK', 'arp', { aSaw: i % 2 ? 0 : 1, aPulse: i % 2, aPW: 0.3, bSaw: 1, bFine: 0.1, cutoff: cut, res: 0.3, envAmt: 0.45, fD: 0.28, fS: 0, aD: 0.3, aS: 0, aR: 0.2, drift: 0.4, choMix: 0.3, dlyMix: 0.3, dlyDiv: 3, dlyType: 1, revMix: 0.2 }, S));
  [['Retro Lead', 0], ['Laser Lead', 1], ['Saxwave', 0], ['Hero Lead', 0], ['Chase Lead', 1], ['Glow Lead', 0]].forEach(([n, sync], i) =>
    add('F', n, 'LEAD', 'lead', m({ vmode: 2, glide: 0.08, layers: 2, aSaw: 1, aPulse: i === 2 ? 1 : 0, aPW: 0.45, bSaw: 1, bFine: 0.08, sync, bFreq: sync ? 7 : 0, pmFenv: sync ? 0.35 : 0, cutoff: 0.6, res: 0.25, envAmt: 0.2, fD: 0.5, fS: 0.6, aA: 0.05, aS: 1, aR: 0.4, drift: 0.4, dlyMix: 0.25, dlyDiv: 3, revMix: 0.25 }, mx([7, 15, 1])), S));
  [['Outrun Bass', 0], ['Pulse Drive Bass', 1], ['Night Bass', 0], ['Arp Bass Retro', 1], ['Detuned Highway', 0]].forEach(([n, pul], i) =>
    add('F', n, 'BASS', 'bass', { vmode: 1, aOct: -1, bOct: -1, aSaw: 1 - pul, aPulse: pul, aPW: 0.4, bSaw: 1, bFine: i === 4 ? 0.15 : 0.06, cutoff: 0.3, res: 0.25, envAmt: 0.45, fD: 0.25, fS: 0.25, aD: 0.35, aS: 0.8, aR: 0.08 }, S));
  [['Retro Keys', 0.45], ['Dream Keys 84', 0.4], ['Chorus Piano', 0.5]].forEach(([n, cut], i) =>
    add('F', n, 'KEYS', 'keys', m(FM, { bFreq: 12, pmOscB: 0.2, pmDestM: 1, fD: 0.45, fS: 0.15, aD: 0.55, aS: 0.25, aR: 0.4, choMix: 0.5, revMix: 0.2 }), S));
  // cyber: FM growls, LFO 2 cutoff, glitches, dark pads
  [['Neural Growl', 7, 0.5], ['Chrome Snarl', 5, 0.6], ['Datacore Bass', 12, 0.45], ['Ghost Signal', 19, 0.3], ['Corrupt Bass', 6, 0.55], ['Mech Growl', 3, 0.5]].forEach(([n, bf, idx], i) =>
    add('F', n, 'BASS', 'bass', m({ vmode: 1, aOct: -1, aSaw: 1, bTri: 1, bSaw: 0, bFreq: bf, mixB: 0, pmOscB: idx, cutoff: 0.45, res: 0.35, envAmt: 0.2, aS: 1, aR: 0.1, drive: 0.4, lfo2Mode: 1, lfo2Rate: 0.5 + 0.05 * (i % 3), lfo2Shape: i % 2 }, mx([2, 8, 0.4], [2, 6, 0.3])), C));
  [['Black Ice Pad', 0.3], ['Megacity Fog', 0.35], ['Rain Neon', 0.4], ['Server Room', 0.32], ['Android Dream', 0.45], ['Undercity', 0.28]].forEach(([n, cut], i) =>
    add('F', n, 'PADS', 'chords', m({ layers: 2, aSaw: 1, bPulse: 1, bSaw: 0, bPW: 0.3, bFreq: 7, bFine: 0.1, cutoff: cut, res: 0.4, envAmt: 0.1, aA: 0.7, aS: 1, aR: 0.85, mixN: 0.1, lfo2Rate: 0.12 + 0.03 * i, lfo2Shape: 5, choMix: 0.4, revMix: 0.45, revSize: 0.9 }, mx([2, 6, 0.25], [10, 14, 0.5])), C));
  [['Glitch Pulse', 0], ['Bit Stutter', 1], ['Data Burst', 0], ['Error Bleep', 1], ['Firewall Zap', 0]].forEach(([n, k], i) =>
    add('F', n, 'FX', 'arp', m({ aPulse: 1, aSaw: 0, aPW: 0.2, mixB: 0, cutoff: 0.7, res: 0.5, aD: 0.3, aS: 0.5, aR: 0.15, lfo2Rate: 0.8, lfo2Mode: 1, lfo2Shape: 5, dlyMix: 0.25, dlyDiv: 4 }, mx([2, 1, 0.3 * (k ? 1 : 0.5)], [2, 6, 0.4], [10, 14, 0.8])), C));
  [['Cyber Lead', 0], ['Hacker Sync', 1], ['Neon Katana', 1], ['Drone Lead', 0]].forEach(([n, sync], i) =>
    add('F', n, 'LEAD', 'lead', m({ vmode: 2, glide: 0.06, aSaw: 1, bPulse: 1, bSaw: 0, sync, bFreq: sync ? 9 : 7, pmFenv: sync ? 0.45 : 0, pmOscA: sync ? 0 : 0.2, cutoff: 0.6, res: 0.35, envAmt: 0.25, aS: 1, aR: 0.2, drive: 0.35, dlyMix: 0.25, dlyDiv: 4, revMix: 0.2 }, mx([7, 8, 0.4])), C));
}
module.exports = out;
