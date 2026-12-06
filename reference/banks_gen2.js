// Pawphet-800 factory sounds, round 2 (banks A, B, C, D, F). AI-written starting points, NOT heard by ear.
// Built from the recipe notes: SupurrSaw recipe comments (hoover, pick, hybrid trance saw, 90s hard trance, rave stabs,
// risers and impacts), studio87musicstuff rave, chiptune-adjacent, synthwave and FM notes.
const m = (...o) => Object.assign({}, ...o);
const mx = (...slots) => { const o = {}; slots.forEach((s, i) => { o['m' + (i + 1) + 's'] = s[0]; o['m' + (i + 1) + 'd'] = s[1]; o['m' + (i + 1) + 'a'] = s[2]; }); return o; };
const FM = { aSaw: 0, aTri: 1, bSaw: 0, bTri: 1, cutoff: 1, envAmt: 0, res: 0, mixB: 0, mixA: 0.8 };
const out = { A: [], B: [], C: [], D: [], F: [] };
const add = (bk, name, cat, demo, ov, genre = '') => out[bk].push([name, cat, demo, ov, genre]);

// ---------- D: HARD DANCE (more) ----------
{
  // pitch-dive leads from the mod envelope (hardstyle and rawstyle), each with its own interval and drive
  const dive = [['Dive Bomb Lead', 0.35, 7], ['Freefall Saw', 0.25, 5], ['Plasma Screech', 0.45, 9], ['Thunder Lead', 0.3, 12], ['Warpath Lead', 0.4, 4], ['Inferno Lead', 0.5, 6], ['Riot Lead', 0.3, 3], ['Venom Sync', 0.45, 10]];
  dive.forEach(([n, d, bf], i) => add('D', n, 'LEAD', 'lead', m({ vmode: 2, glide: 0.03, aSaw: i % 2, aPulse: 1 - (i % 2), bSaw: 1, bOct: 1, sync: 1, bFreq: bf, mixB: 0.5, cutoff: 0.7, res: 0.4, envAmt: 0.2, pmFenv: 0.35, aS: 1, aR: 0.15, drive: 0.55, meD: 0.22 + 0.02 * i, revMix: 0.12 }, mx([5, 1, d], [7, 6, 0.3], [6, 7, 0.2])), 'HARDSTYLE'));
  // reverse basses and tails
  ['Tail Snap', 'Night Pump Bass', 'Rawstyle Tail', 'Euro Tail', 'Psy Tail', 'Clean Tail'].forEach((n, i) =>
    add('D', n, 'BASS', 'bass', m({ vmode: 1, aOct: -1, bOct: -1, aSaw: 1, bSaw: i % 2, bPulse: 1 - (i % 2), mixB: 0.45, cutoff: 0.3 + 0.02 * i, res: 0.25, envAmt: 0.3, fA: 0.35 + 0.03 * i, fD: 0.3, fS: 0.5, aA: 0.3, aD: 0.3, aS: 0.9, aR: 0.06, drive: 0.35 + 0.05 * i }, mx([5, 6, 0.3])), 'HARDSTYLE'));
  // hardcore and happy hardcore
  ['Sugar Pluck', 'Bounce Stab HC', 'Candy Lead', 'Rainbow Stab', 'Happy Rave Lead', 'Glowstick Lead', 'Pogo Pluck', 'Smile Synth'].forEach((n, i) =>
    add('D', n, i % 2 ? 'CHORD' : (i % 4 === 0 ? 'PLUCK' : 'LEAD'), i % 2 ? 'stab' : (i % 4 === 0 ? 'pluck' : 'lead'), m({ layers: 2, vmode: i % 2 ? 5 : 4, uniVoices: 4, uniDetune: 0.3, aSaw: 1, bPulse: 1, bSaw: 0, bPW: 0.3, bFreq: 12, mixB: 0.35, cutoff: 0.6, res: 0.15, envAmt: 0.35, fD: 0.3, fS: i % 4 === 0 ? 0 : 0.35, aD: 0.35, aS: i % 4 === 0 ? 0 : 0.9, aR: 0.25, glide: 0.04, drive: 0.25, dlyMix: 0.2, dlyDiv: 3, revMix: 0.2 }, mx([7, 15, 1])), 'HAPPY HC'));
  // gabber and industrial
  ['Hammer Lead', 'Terror Stab', 'Rotterdam Rush', 'Steel Pulse', 'Doom Lead', 'Crusher Lead'].forEach((n, i) =>
    add('D', n, i % 2 ? 'CHORD' : 'LEAD', i % 2 ? 'stab' : 'lead', m({ vmode: i % 2 ? 0 : 2, aPulse: 1, aSaw: 0, aPW: 0.5, bSaw: 1, bFreq: [7, 5, 12, 6, 1, 7][i], mixB: 0.5, cutoff: 0.55, res: 0.35, envAmt: 0.35, fD: 0.25, fS: 0.3, aD: 0.3, aS: i % 2 ? 0 : 1, aR: 0.15, drive: 0.7, fuzz: 0.2 }, mx([5, 1, 0.15])), 'HARDCORE'));
  // hard trance
  ['Hard Trance Saw', 'Acid Hammer', 'Pumping Lead', 'Stomp Stab', 'Tribal Pulse', 'Hard Pluck 99', 'Highway Night Lead', 'Laser Hard'].forEach((n, i) =>
    add('D', n, i === 3 ? 'CHORD' : i === 5 ? 'PLUCK' : 'LEAD', i === 3 ? 'stab' : i === 5 ? 'pluck' : (i === 1 ? 'acid' : 'lead'), m({ layers: 2, aSaw: 1, bSaw: 1, bFine: 0.15, bOct: i % 3 === 0 ? 1 : 0, cutoff: i === 1 ? 0.3 : 0.55, res: i === 1 ? 0.7 : 0.25, envAmt: 0.45, fD: 0.3, fS: 0.2, aD: 0.4, aS: i === 5 ? 0 : 0.85, aR: 0.2, drive: 0.4, dlyMix: 0.2, dlyDiv: 3, revMix: 0.18 }, i === 2 ? m(mx([2, 13, -0.7]), { lfo2Mode: 1, lfo2Shape: 3, lfo2Rate: 0.5 }) : i === 7 ? mx([5, 1, 0.6]) : {}), 'HARD TRANCE'));
  // donk and scouse extras
  ['Donk Bounce', 'Scouse Pluck', 'Bouncy Knock', 'Wobble Donk'].forEach((n, i) =>
    add('D', n, i === 1 ? 'PLUCK' : 'BASS', i === 1 ? 'pluck' : 'bass', m(FM, { mixA: 0.9, aOct: i === 1 ? 0 : -1, bFreq: [24, 19, 12, 24][i], pmOscB: 0.5, pmDestM: 1, fD: 0.16, fS: 0, aD: 0.28, aS: i === 1 ? 0 : 0.5, aR: 0.1, vmode: 1, drive: 0.3 }, i === 3 ? m(mx([2, 8, 0.3]), { lfo2Mode: 1, lfo2Rate: 0.67 }) : {}), 'HARD HOUSE'));
  // sweeps, impacts, sirens
  ['Air Raid', 'Rave Alarm', 'Rising Saws', 'Snare Roll Synth', 'Sub Drop', 'Hard Impact', 'Reverse Sweep', 'Uplifter Cat'].forEach((n, i) =>
    add('D', n, 'FX', i === 4 || i === 5 ? 'bass' : 'lead', m({ aSaw: i % 2, aPulse: 1 - (i % 2), mixN: i === 3 || i === 6 ? 0.5 : 0.1, cutoff: 0.5, res: 0.45, envAmt: 0.3, aA: [0, 0, 0.7, 0, 0, 0, 0.8, 0.8][i], aS: i === 4 || i === 5 ? 0 : 1, aD: 0.7, aR: 0.5, lfoShape: 1, lfoRate: 0.75, lfoAmt: i < 2 ? 0.6 : 0, lfoFreq: 1, meA: [0, 0, 0.85, 0, 0, 0, 0.8, 0.85][i], meD: 0.6, meS: i === 2 || i === 7 ? 1 : 0, drive: 0.35, revMix: 0.3 }, mx([5, 1, [0, 0, 0.5, 0, -0.9, -0.6, 0.3, 0.6][i]], [5, 6, 0.4])), 'HARDSTYLE'));
}

// ---------- F: SYNTHWAVE & CYBER (more) ----------
{
  const S = 'SYNTHWAVE', C = 'CYBERPUNK';
  ['Miami Pluck', 'Pastel Pluck', 'Cassette Pluck', 'Dusk Pluck', 'Chrome Pluck', 'Snapshot Pluck'].forEach((n, i) =>
    add('F', n, 'PLUCK', 'pluck', { aSaw: i % 2 ? 0 : 1, aPulse: i % 2, aPW: 0.35, bSaw: 1, bFine: 0.1, cutoff: 0.32 + 0.02 * i, res: 0.25, envAmt: 0.5, fD: 0.32, fS: 0, aD: 0.4, aS: 0, aR: 0.35, drift: 0.5, choMix: 0.4, dlyMix: 0.25, dlyDiv: 3, dlyType: 1, revMix: 0.25 }, S));
  ['Starlight Lead', 'Moon Racer', 'Pulse Hero', 'Sunset Solo', 'Turbo Solo', 'Synthwave Whistle'].forEach((n, i) =>
    add('F', n, 'LEAD', 'lead', m({ vmode: 2, glide: 0.08, aSaw: i === 5 ? 0 : 1, aTri: i === 5 ? 1 : 0, aPulse: i === 2 ? 1 : 0, bSaw: i === 5 ? 0 : 1, bTri: i === 5 ? 1 : 0, bFine: 0.08, bOct: i === 4 ? 1 : 0, cutoff: 0.62, res: 0.2, envAmt: 0.2, aA: 0.05, aS: 1, aR: 0.45, drift: 0.4, choMix: 0.3, dlyMix: 0.3, dlyDiv: 3, revMix: 0.3 }, mx([7, 15, 1], [9, 6, 0.3])), S));
  ['Electric Daydream Pad', 'Glow Grid Pad', 'Magenta Pad', 'Teal Horizon', 'Lunar Pad', 'Aurora Synth'].forEach((n, i) =>
    add('F', n, 'PADS', 'chords', m({ layers: 3, vmode: i % 2 ? 4 : 0, uniVoices: 3, uniDetune: 0.25, aSaw: 1, bSaw: 1, bFine: 0.1, cutoff: 0.42 + 0.02 * i, res: 0.25, envAmt: 0.2, fA: 0.6, fD: 0.8, fS: 0.5, aA: 0.65, aD: 0.6, aS: 0.9, aR: 0.8, drift: 0.55, choMix: 0.5, revMix: 0.45, revSize: 0.85 }, mx([1, 6, 0.1])), S));
  ['Retro Tom Synth', 'Synth Drum Cat', 'Clap Zap', 'Tom Drop'].forEach((n, i) =>
    add('F', n, 'FX', 'arp', m({ aTri: i === 2 ? 0 : 1, aSaw: 0, mixN: i === 2 ? 0.8 : 0.05, mixB: 0, cutoff: 0.7, res: 0.2, aD: 0.35, aS: 0, aR: 0.25, meD: 0.3, revMix: 0.25 }, mx([5, 1, i === 2 ? 0 : 0.5])), S));
  ['Gated Snare Synth', 'Bass Stab 86', 'Chord Memory', 'Brass Stab 85'].forEach((n, i) =>
    add('F', n, i === 1 ? 'BASS' : 'CHORD', i === 1 ? 'bass' : 'stab', { vmode: i === 2 ? 5 : 0, aSaw: 1, bSaw: 1, bFine: 0.12, mixN: i === 0 ? 0.6 : 0, cutoff: 0.48, res: 0.2, envAmt: 0.45, fD: 0.3, fS: 0, aD: 0.35, aS: 0, aR: 0.25, choMix: 0.3, revMix: 0.3 }, S));
  // cyberpunk
  ['Netrunner Bass', 'Implant Growl', 'Neon Wolf', 'Black Market Bass', 'Overclock Bass', 'Chrome Reese'].forEach((n, i) =>
    add('F', n, 'BASS', 'bass', m({ vmode: 1, aOct: -1, bOct: -1, aSaw: 1, bSaw: 1, bFine: 0.15, pmOscA: 0.1 * (i % 3), cutoff: 0.35, res: 0.4, envAmt: 0.25, aS: 1, aR: 0.1, drive: 0.45, lfo2Mode: 1, lfo2Rate: 0.5 + 0.05 * (i % 3), lfo2Shape: [0, 1, 4][i % 3] }, mx([2, 6, 0.35], [2, 8, 0.2])), C));
  ['Hologram Lead', 'Ice Breaker', 'Neon Blade', 'Synth Samurai', 'Cyberdeck Lead', 'Static Lead'].forEach((n, i) =>
    add('F', n, 'LEAD', 'lead', m({ vmode: 2, glide: 0.05, aSaw: 1, bPulse: 1, bSaw: 0, bFreq: [7, 12, 5, 7, 12, 0][i], pmOscB: 0.15 + 0.05 * (i % 3), pmOscA: 0.1, cutoff: 0.6, res: 0.3, envAmt: 0.3, aS: 1, aR: 0.25, drive: 0.3, dlyMix: 0.25, dlyDiv: 4, revMix: 0.25 }, mx([5, 8, 0.4], [7, 6, 0.3]), { meD: 0.4 }), C));
  ['Sprawl Drone', 'Acid Rain Pad', 'Toxic Air', 'Smog Layer', 'Rain Runner Cat', 'Synth Noir'].forEach((n, i) =>
    add('F', n, 'PADS', 'chords', m({ layers: 2, aSaw: 1, bSaw: 1, bFreq: [7, 0, 5, 12, 7, 3][i], bFine: 0.15, cutoff: 0.35, res: 0.45, envAmt: 0.15, aA: 0.75, aS: 1, aR: 0.9, mixN: 0.12, lfo2Rate: 0.15, lfo2Shape: i % 2 ? 5 : 0, drive: 0.15, choMix: 0.45, revMix: 0.5, revSize: 0.9 }, mx([2, 6, 0.3], [10, 14, 0.4], [10, 3, 0.05])), C));
  ['Scanner Arp', 'Encryption', 'Packet Loss', 'Neural Arp', 'Mainframe', 'Bitstream'].forEach((n, i) =>
    add('F', n, 'PLUCK', 'arp', m({ aPulse: 1, aSaw: 0, aPW: 0.25, bSaw: 1, bFreq: 12, mixB: 0.3, cutoff: 0.4, res: 0.5, envAmt: 0.45, fD: 0.2, fS: 0, aD: 0.22, aS: 0, aR: 0.12, dlyMix: 0.3, dlyDiv: 4, dlyType: 2, revMix: 0.15 }, mx([10, 6, 0.25], [10, 14, 0.6])), C));
}

// ---------- C: TRANCE (more) ----------
{
  ['Classic 99 Lead', 'Gate Smasher Cat', 'Sky Saw 2000', 'Silver Sunrise', 'Orbit Lead', 'Contact Lead', 'Bliss Lead', 'Aurora Lead'].forEach((n, i) =>
    add('C', n, 'LEAD', 'lead', m({ layers: 3, layerOct: i % 2, vmode: 4, uniVoices: 6 + 2 * (i % 2), uniDetune: 0.28 + 0.02 * (i % 4), uniSpread: 1, aSaw: 1, bSaw: 1, bOct: 1, mixB: 0.3, cutoff: 0.72, res: 0.1, envAmt: 0.2, fA: 0.05, fD: 0.5, fS: 0.5, aA: 0.03, aS: 1, aR: 0.45, mixN: 0.04, choMix: 0.2, dlyMix: 0.25, dlyDiv: 3, dlyType: 2, revMix: 0.3, revSize: 0.75 }, mx([7, 15, 1])), i < 4 ? 'TRANCE' : 'UPLIFTING'));
  ['Arp Cascade', 'Twinkle Arp', 'Spark Arp', 'Ocean Arp', 'Pixel Pluck Trance', 'Star Pluck', 'Echo Pluck', 'Bounce Arp Trance'].forEach((n, i) =>
    add('C', n, 'PLUCK', i % 2 ? 'pluck' : 'arp', m({ aTri: i % 3 === 0 ? 1 : 0, aSaw: i % 3 === 0 ? 0 : 1, bPulse: 1, bSaw: 0, bPW: 0.25, bFreq: 12, mixB: 0.3, cutoff: 0.3 + 0.015 * i, res: 0.2, envAmt: 0.5, fD: 0.3, fS: 0, aD: 0.35, aS: 0, aR: 0.35, dlyMix: 0.35, dlyDiv: 2 + (i % 2), dlyType: 2, revMix: 0.3 }, mx([6, 6, 0.3])), 'TRANCE'));
  ['Pad Elysium', 'Eternal Pad', 'Cloud Nine Pad', 'Ascend Pad', 'Glass Choir Trance', 'Atlantis Pad', 'Halo Pad', 'Sunrise Strings'].forEach((n, i) =>
    add('C', n, i === 7 ? 'STRINGS' : 'PADS', 'chords', m({ layers: 3, vmode: 4, uniVoices: 3, uniDetune: 0.3, uniSpread: 1, aSaw: i % 3 ? 1 : 0, aTri: i % 3 ? 0 : 1, bSaw: 1, bFreq: i % 2 ? 12 : 0, bFine: 0.05, mixB: 0.4, cutoff: 0.5, res: 0.15, envAmt: 0.15, fA: 0.6, aA: 0.7, aD: 0.6, aS: 0.9, aR: 0.85, choMix: 0.45, revMix: 0.5, revSize: 0.9 }, mx([2, 6, 0.1], [1, 14, 0.15])), 'TRANCE'));
  ['Offbeat Rumble', 'Prog Bass Line', 'Deep Trance Bass', 'Driving Bass'].forEach((n, i) =>
    add('C', n, 'BASS', 'bass', { vmode: 1, aOct: -1, bOct: -1, aSaw: 1, bSaw: i % 2, bPulse: 1 - (i % 2), mixB: 0.4, cutoff: 0.28 + 0.02 * i, res: 0.25, envAmt: 0.45, fD: 0.25, fS: 0.05, aD: 0.28, aS: 0.4, aR: 0.08 }, 'PROGRESSIVE'));
  ['Trance Brass', 'Anthem Stab', 'Big Room Chord', 'Saw Chord Wide'].forEach((n, i) =>
    add('C', n, i === 0 ? 'BRASS' : 'CHORD', i === 0 ? 'brass' : 'stab', { layers: 3, vmode: i === 1 ? 5 : 0, aSaw: 1, bSaw: 1, bFreq: 12, mixB: 0.3, cutoff: 0.52, res: 0.15, envAmt: 0.4, fA: i === 0 ? 0.2 : 0, fD: 0.35, fS: i === 0 ? 0.45 : 0.1, aD: 0.4, aS: i === 0 ? 0.9 : 0.15, aR: 0.3, choMix: 0.2, revMix: 0.25 }, 'TRANCE'));
}

// ---------- B: FM (more) ----------
{
  const R = [[12, 0], [19, 0], [24, 0], [4, 1], [7, 1], [16, 0], [10, 1], [9, 0]];
  ['Morning Bell', 'Ice Chime', 'Steel Drum Cat', 'Cowbell Kitty', 'Tubular Mew', 'Bottle Blow', 'Toy Piano', 'Music Box', 'Vibraphone Cat', 'Marimba Pad', 'Glock Paw', 'Bowl Ring'].forEach((n, i) => {
    const [st, oc] = R[i % R.length];
    add('B', n, 'KEYS', 'keys', m(FM, { bFreq: st, bOct: oc, pmOscB: 0.25 + 0.04 * (i % 5), pmDestM: 1, fA: 0, fD: 0.4 + 0.03 * (i % 6), fS: i === 9 ? 0.4 : 0, aA: i === 9 ? 0.4 : 0, aD: 0.5 + 0.03 * (i % 6), aS: i === 9 ? 0.8 : 0, aR: 0.5, lfoShape: 0, lfoRate: 0.5, lfoAmt: i === 8 ? 0.15 : 0, lfoFreq: 1, revMix: 0.25, revSize: 0.65 }, mx([6, 8, 0.25])));
  });
  ['Digital FM Bass', 'Solid Bass FM', 'Late Night FM Bass', 'Funky FM Bass'].forEach((n, i) =>
    add('B', n, 'BASS', 'bass', m(FM, { aSaw: i === 3 ? 1 : 0, aTri: i === 3 ? 0 : 1, mixA: 0.9, aOct: -1, bFreq: [12, 0, 12, 24][i], pmOscB: 0.45 + 0.05 * i, pmDestM: 1, fD: 0.25, fS: 0.15, aD: 0.4, aS: 0.6, aR: 0.08, vmode: 1 }, mx([6, 8, 0.3]))));
  ['FM Pad Drift', 'Crystal Choir', 'Bell Pad', 'Glass Strings'].forEach((n, i) =>
    add('B', n, 'PADS', 'chords', m(FM, { bFreq: [19, 12, 24, 12][i], bFine: 0.05, pmOscB: 0.15 + 0.05 * i, pmDestM: i === 2 ? 1 : 0, fD: 0.8, fS: 0.3, aA: 0.55, aD: 0.6, aS: 0.85, aR: 0.8, choMix: 0.45, revMix: 0.4, revSize: 0.85 }, mx([2, 8, 0.15]))));
  ['FM Clav', 'Tine Pluck', 'Bright Pluck FM', 'Synth Harp'].forEach((n, i) =>
    add('B', n, 'PLUCK', 'pluck', m(FM, { aSaw: i === 0 ? 1 : 0, aTri: i === 0 ? 0 : 1, bFreq: [12, 24, 19, 12][i], pmOscB: 0.35, pmDestM: 1, fD: 0.25, fS: 0, aD: 0.35, aS: 0, aR: 0.3, dlyMix: 0.15, dlyDiv: 3, revMix: 0.18 }, mx([6, 8, 0.4]))));
}

// ---------- A: CLASSIC (more) ----------
{
  ['Velvet Brass 2', 'Polysynth Strings', 'Analog Choir', 'Vintage Sweep', 'Poly Pulse Pad', 'Lush Ensemble', 'Warm Keys Analog', 'Thick Unison Lead', 'Soft Sync Pad', 'Glide Lead Mono', 'Duo Lead', 'Fifth Lead', 'Octave Stack', 'Resonant Sweep', 'Bass Pluck Poly', 'Analog Harp', 'Pulse Bell', 'Noise Hat Synth', 'Tom Tom Synth', 'Kick Synth Cat', 'Brass Swell', 'String Machine Cat'].forEach((n, i) => {
    const pad = [2, 3, 4, 5, 8, 21].includes(i), lead = [7, 9, 10, 11, 12].includes(i), perc = [17, 18, 19].includes(i);
    add('A', n, pad ? (i === 21 || i === 1 ? 'STRINGS' : 'PADS') : lead ? 'LEAD' : perc ? 'FX' : i === 14 ? 'BASS' : i === 15 || i === 16 ? 'PLUCK' : i === 0 || i === 20 ? 'BRASS' : 'KEYS',
      pad ? 'chords' : lead ? 'lead' : perc ? 'arp' : i === 14 ? 'bass' : i === 0 || i === 20 ? 'brass' : 'keys',
      m({ aSaw: i % 3 ? 1 : 0, aPulse: i % 3 ? 0 : 1, aPW: 0.35, bSaw: 1, bFine: 0.08, bFreq: i === 11 ? 7 : i === 12 ? 12 : 0, sync: i === 8 ? 1 : 0, pmFenv: i === 8 ? 0.2 : 0,
        vmode: lead ? (i === 7 ? 3 : 2) : i === 14 ? 1 : 0, glide: lead ? 0.08 : 0, aOct: i === 14 || i === 19 ? -1 : 0,
        cutoff: pad ? 0.45 : perc ? 0.6 : 0.52, res: i === 13 ? 0.7 : 0.2, envAmt: i === 13 ? 0.7 : 0.35, fA: pad || i === 20 ? 0.4 : 0, fD: 0.45, fS: pad || lead ? 0.5 : 0.1,
        aA: pad ? 0.5 : i === 20 ? 0.45 : 0, aD: 0.5, aS: perc || i === 15 || i === 16 ? 0 : pad || lead ? 0.9 : 0.3, aR: pad ? 0.7 : 0.35, mixN: i === 17 ? 0.9 : 0,
        mixA: i === 17 ? 0 : 0.7, mixB: i === 17 ? 0 : 0.5, choMix: pad ? 0.4 : 0.15, revMix: pad ? 0.3 : 0.15, meD: 0.25 }, perc && i !== 17 ? mx([5, 1, 0.5]) : lead ? mx([7, 15, 1]) : {}));
  });
}
module.exports = out;
