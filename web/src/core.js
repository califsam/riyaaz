// Riyaz web core: the same musical logic as the C++ engine, in plain JS.
// No Web Audio here, so it can be unit-tested in Node (web/test/core.test.js).

const Core = (() => {
  // ---------- tuning ----------
  const centsToRatio = c => Math.pow(2, c / 1200);
  const ratioToCents = r => 1200 * Math.log2(r);

  // Just-intonation cents for each swara. Lower-case = komal, M = tivra.
  const SWARA_CENTS = { S: 0, r: 112, R: 204, g: 316, G: 386, m: 498, M: 590, P: 702,
                        d: 814, D: 884, n: 1018, N: 1088 };
  const SWARA_NAME = { S: 'Sa', r: 'komal Re', R: 'Re', g: 'komal Ga', G: 'Ga', m: 'Ma', M: 'tivra Ma',
                       P: 'Pa', d: 'komal Dha', D: 'Dha', n: 'komal Ni', N: 'Ni' };

  // Notation: '.' before = mandra (lower octave), "'" after = taar (upper octave).
  function parseNote(tok) {
    let oct = 0, t = tok;
    if (t.startsWith('.')) { oct = -1; t = t.slice(1); }
    if (t.endsWith("'")) { oct = 1; t = t.slice(0, -1); }
    if (!(t in SWARA_CENTS)) throw new Error('bad note ' + tok);
    return { sw: t, oct };
  }
  function noteCents(tok, raga) {
    const { sw, oct } = parseNote(tok);
    const c = (raga && raga.shruti && raga.shruti[sw] != null) ? raga.shruti[sw] : SWARA_CENTS[sw];
    return c + 1200 * oct;
  }
  const noteHz = (tok, saHz, raga) => saHz * centsToRatio(noteCents(tok, raga));

  // ---------- ragas ----------
  // first = recommended first tanpura string. shruti = raga-specific intonation (cents).
  // Vadi/samvadi follow common Hindustani usage; some gharanas differ.
  const RAGAS = [
    { name: 'Yaman', thaat: 'Kalyan', time: 'Evening', first: 'Pa',
      aroha: '.N R G M D N S\'', avaroha: 'S\' N D P M G R S', vadi: 'G', samvadi: 'N' },
    { name: 'Bhupali', thaat: 'Kalyan', time: 'Evening', first: 'Pa',
      aroha: 'S R G P D S\'', avaroha: 'S\' D P G R S', vadi: 'G', samvadi: 'D' },
    { name: 'Bilawal', thaat: 'Bilawal', time: 'Morning', first: 'Pa',
      aroha: 'S R G m P D N S\'', avaroha: 'S\' N D P m G R S', vadi: 'D', samvadi: 'G' },
    { name: 'Bihag', thaat: 'Bilawal', time: 'Night', first: 'Pa',
      aroha: '.N S G m P N S\'', avaroha: 'S\' N D P M G m G R S', vadi: 'G', samvadi: 'N' },
    { name: 'Durga', thaat: 'Bilawal', time: 'Night', first: 'Pa',
      aroha: 'S R m P D S\'', avaroha: 'S\' D P m R S', vadi: 'm', samvadi: 'S' },
    { name: 'Hamsadhwani', thaat: 'Bilawal', time: 'Evening', first: 'Pa',
      aroha: 'S R G P N S\'', avaroha: 'S\' N P G R S', vadi: 'S', samvadi: 'P' },
    { name: 'Khamaj', thaat: 'Khamaj', time: 'Night', first: 'Pa',
      aroha: 'S G m P D N S\'', avaroha: 'S\' n D P m G R S', vadi: 'G', samvadi: 'N' },
    { name: 'Desh', thaat: 'Khamaj', time: 'Night', first: 'Pa',
      aroha: 'S R m P N S\'', avaroha: 'S\' n D P m G R G .N S', vadi: 'R', samvadi: 'P' },
    { name: 'Kafi', thaat: 'Kafi', time: 'Night', first: 'Pa',
      aroha: 'S R g m P D n S\'', avaroha: 'S\' n D P m g R S', vadi: 'P', samvadi: 'S' },
    { name: 'Bhimpalasi', thaat: 'Kafi', time: 'Afternoon', first: 'Pa',
      aroha: '.n S g m P n S\'', avaroha: 'S\' n D P m g R S', vadi: 'm', samvadi: 'S' },
    { name: 'Bageshree', thaat: 'Kafi', time: 'Night', first: 'Ma',
      aroha: '.n S g m D n S\'', avaroha: 'S\' n D m P D m g R S', vadi: 'm', samvadi: 'S' },
    { name: 'Asavari', thaat: 'Asavari', time: 'Morning', first: 'Pa',
      aroha: 'S R m P d S\'', avaroha: 'S\' n d P m g R S', vadi: 'd', samvadi: 'g' },
    { name: 'Darbari Kanada', thaat: 'Asavari', time: 'Night', first: 'Pa',
      aroha: 'S R g m P d n S\'', avaroha: 'S\' d n P m P g m R S', vadi: 'R', samvadi: 'P',
      shruti: { g: 294, d: 792 }, note: 'Ati-komal Ga and Dha, sung with slow andolan' },
    { name: 'Bhairavi', thaat: 'Bhairavi', time: 'Morning', first: 'Pa',
      aroha: 'S r g m P d n S\'', avaroha: 'S\' n d P m g r S', vadi: 'm', samvadi: 'S' },
    { name: 'Malkauns', thaat: 'Bhairavi', time: 'Night', first: 'Ma',
      aroha: 'S g m d n S\'', avaroha: 'S\' n d m g S', vadi: 'm', samvadi: 'S',
      shruti: { g: 294, d: 792, n: 996 } },
    { name: 'Bhairav', thaat: 'Bhairav', time: 'Morning', first: 'Pa',
      aroha: 'S r G m P d N S\'', avaroha: 'S\' N d P m G r S', vadi: 'd', samvadi: 'r',
      shruti: { r: 90, d: 792 }, note: 'Re and Dha sung low, with andolan' },
    { name: 'Ahir Bhairav', thaat: 'Bhairav', time: 'Morning', first: 'Pa',
      aroha: 'S r G m P D n S\'', avaroha: 'S\' n D P m G r S', vadi: 'm', samvadi: 'S',
      note: 'Bhairav below (komal Re) meets Kafi above (shuddha Dha, komal Ni)' },
    { name: 'Todi', thaat: 'Todi', time: 'Morning', first: 'Pa',
      aroha: 'S r g M d N S\'', avaroha: 'S\' N d P M g r S', vadi: 'd', samvadi: 'g',
      shruti: { r: 90, g: 294, d: 792 } },
    { name: 'Marwa', thaat: 'Marwa', time: 'Sunset', first: 'Ni',
      aroha: 'S r G M D N S\'', avaroha: 'S\' N D M G r S', vadi: 'r', samvadi: 'D',
      note: 'Pa is omitted, so the tanpura uses Ni' },
    { name: 'Puriya Dhanashree', thaat: 'Purvi', time: 'Sunset', first: 'Pa',
      aroha: '.N r G M P d N S\'', avaroha: 'S\' N d P M G r S', vadi: 'P', samvadi: 'r' },
  ].map(r => ({ ...r, arohaNotes: r.aroha.split(' '), avarohaNotes: r.avaroha.split(' ') }));

  // The set of swaras a raga uses (no octave marks).
  const ragaSwaras = r => [...new Set([...r.arohaNotes, ...r.avarohaNotes].map(t => parseNote(t).sw))]
    .sort((a, b) => SWARA_CENTS[a] - SWARA_CENTS[b]);

  // Nearest swara of a raga to a frequency (for future pitch feedback).
  function nearestSwara(hz, saHz, raga) {
    const c = ratioToCents(hz / saHz);
    const oct = Math.floor(c / 1200), within = c - 1200 * oct;
    let best = null;
    for (const sw of raga ? ragaSwaras(raga) : Object.keys(SWARA_CENTS)) {
      for (const base of [0, 1200]) {
        const target = noteCents(sw, raga) + base;
        const off = within - target;
        if (!best || Math.abs(off) < Math.abs(best.offset)) best = { sw, oct: oct + base / 1200, offset: off };
      }
    }
    if (best.oct > oct && best.sw === 'S') return best;
    return best;
  }

  // ---------- tanpura ----------
  // First-string choices and their ratio to middle Sa (just intonation, mandra octave).
  const FIRST = { Pa: 3 / 4, Ma: 2 / 3, Ni: 15 / 16, Sa: 1 / 2, Re: 9 / 16, Ga: 5 / 8, Dha: 5 / 6 };
  const FIRST_ROLE = { Pa: 'pa', Ma: 'ma', Ni: 'ni', Sa: 'lowsa', Re: 're', Ga: 'ga', Dha: 'dha' };
  const ROLE_RATIO = { pa: 3 / 4, ma: 2 / 3, ni: 15 / 16, sa: 1, lowsa: 1 / 2, re: 9 / 16, ga: 5 / 8, dha: 5 / 6 };
  const JODI_CENTS = 1.2;   // the two middle Sa strings beat very slightly

  // The four strings of one tanpura: [role, ratio to Sa].
  function strings(first) {
    return [[FIRST_ROLE[first], FIRST[first]], ['sa', 1], ['sa', centsToRatio(JODI_CENTS)], ['lowsa', 0.5]];
  }
  // Seconds from this pluck to the next: one beat per string, the last string also takes the rest beats.
  const gapSeconds = (slot, beats, cycle) => (slot === 3 ? beats - 3 : 1) / beats * cycle;

  // Placeholder pluck (same model as desktop/tools/make_placeholder_plucks.py):
  // sliding jawari notches, buzz centred 0.3-3 kHz, soft finger attack, slow shimmer.
  function genPluck(f0, sr, seconds = 8, soft = 0.6, seed = 1) {
    let s = seed >>> 0 || 1;
    const rnd = () => ((s = (s * 1664525 + 1013904223) >>> 0) / 4294967296);
    const N = Math.floor(seconds * sr), out = new Float32Array(N), B = 64;
    const tilt = f => {
      const lf = Math.log2(Math.max(f, 20) / 1400);
      return (lf < 0 ? -1.6 : -3.0) * lf * lf - 6 * Math.max(0, Math.log2(Math.max(f, 1) / 6000))
             - soft * 4 * Math.max(0, Math.log2(Math.max(f, 1) / 1500));
    };
    const K = Math.min(Math.floor(11000 / f0), Math.floor(0.45 * sr / f0));
    // pitch settles from +6 cents; tracked as one shared phase so partials stay harmonic
    const phase = new Float64Array(N);
    let ph = 0;
    for (let i = 0; i < N; i++) {
      phase[i] = ph;
      ph += 2 * Math.PI * f0 * Math.pow(2, (6 * Math.exp(-i / sr / 0.25)) / 1200) / sr;
    }
    for (let k = 1; k <= K; k++) {
      const fk = f0 * k, base = Math.pow(10, tilt(fk) / 20), p0 = rnd() * 2 * Math.PI;
      const r1 = 0.3 + 1.3 * rnd(), r2 = 0.3 + 1.3 * rnd(), q1 = rnd() * 6.283, q2 = rnd() * 6.283;
      const bloomT = (0.012 + 0.0025 * Math.min(k, 40)) * (1 + 1.5 * soft);
      const decT = 7.5 / (1 + 0.012 * k), combFloor = 0.12 + 0.25 * soft, shim = 1 - 0.4 * soft;
      let prevA = 0;
      for (let b = 0; b < N; b += B) {
        const t = (b + B) / sr;
        const notch = 1800 + 2400 * Math.exp(-t / 1.1);
        const comb = combFloor + Math.abs(Math.sin(Math.PI * k * f0 / notch));
        const sh = Math.pow(10, shim * (0.9 * Math.sin(6.283 * r1 * t + q1) + 0.6 * Math.sin(6.283 * r2 * t + q2)) / 20);
        const a = base * comb * (1 - Math.exp(-t / bloomT)) * Math.exp(-t / decT) * sh;
        const end = Math.min(b + B, N), da = (a - prevA) / (end - b);
        let amp = prevA;
        for (let i = b; i < end; i++) { out[i] += amp * Math.sin(k * phase[i] + p0); amp += da; }
        prevA = a;
      }
    }
    // soft finger contact and a fade at the end
    let peak = 0; for (let i = 0; i < N; i++) peak = Math.max(peak, Math.abs(out[i]));
    const n = Math.floor(0.03 * sr);
    for (let i = 0; i < n; i++) out[i] += (rnd() * 2 - 1) * (1 - i / n) * 0.15 * (1 - 0.6 * soft) * peak * 0.3;
    const m = Math.floor(0.5 * sr);
    for (let i = N - m; i < N; i++) out[i] *= (N - i) / m;
    peak = 0; for (let i = 0; i < N; i++) peak = Math.max(peak, Math.abs(out[i]));
    for (let i = 0; i < N; i++) out[i] *= 0.7 / peak;
    return out;
  }

  // ---------- tabla ----------
  // Modal synthesis. Each mode is a PAIR of close frequencies (a real drumhead's
  // near-degenerate modes), which beat and give the ring its "wah". Strokes start
  // sharp and settle (tension relaxes), and every hit has a finger slap; the bayan
  // also has a low thump. modes: [ratio, amp, t60 s, split]. glide: [cents, tau s].
  // noise: [type 'bp'|'lp', amp, Hz, Q, decay s].
  const STROKES = {
    Na:  { bayan: false, glide: [25, .03],
           modes: [[1, .35, .15, .004], [2, 1, .80, .006], [3, .70, .60, .006], [4, .45, .45, .008],
                   [5, .30, .35, .008], [6.1, .12, .12, .01], [7.3, .08, .08, .01]],
           noise: [['bp', .25, 3500, 1, .004]] },
    Tin: { bayan: false, glide: [15, .03],
           modes: [[1, .80, .60, .003], [2, .55, .50, .005], [3, .35, .40, .006], [4, .15, .30, .008], [5, .08, .25, .008]],
           noise: [['bp', .12, 2500, .8, .005]] },
    Tun: { bayan: false, glide: [30, .05],
           modes: [[1, 1, 1.2, .002], [2, .20, .50, .004], [3, .08, .35, .005]],
           noise: [['bp', .08, 1500, .7, .008]] },
    Ti:  { bayan: false, glide: [0, .01],
           modes: [[1, .40, .06, .01], [2, .25, .05, .01], [3, .15, .04, .01]],
           noise: [['bp', .50, 1800, .7, .015], ['lp', .15, 600, 0, .01]] },
    Ra:  { bayan: false, glide: [0, .01],
           modes: [[1, .35, .05, .01], [2, .20, .04, .01], [3, .10, .035, .01]],
           noise: [['bp', .40, 1300, .7, .014], ['lp', .15, 500, 0, .01]] },
    Ge:  { bayan: true, glide: [180, .08],
           modes: [[1, 1, 1.0, .01], [1.59, .30, .50, .01], [2.14, .15, .35, .01], [2.65, .08, .25, .01]],
           noise: [['lp', .50, 250, 0, .02], ['bp', .10, 600, .7, .008]] },
    Ke:  { bayan: true, glide: [0, .01],
           modes: [[1, .40, .05, .02], [1.59, .20, .04, .02]],
           noise: [['bp', .70, 900, .5, .03], ['lp', .40, 300, 0, .02]] },
  };
  const BOLS = { Dha: ['Na', 'Ge'], Dhin: ['Tin', 'Ge'], Dhi: ['Tin', 'Ge'], Na: ['Na'], Ta: ['Na'], Tin: ['Tin'],
                 Tu: ['Tun'], Tun: ['Tun'], Ti: ['Ti'], Te: ['Ti'], Ra: ['Ra'], Ge: ['Ge'], Ghe: ['Ge'],
                 Ke: ['Ke'], Ki: ['Ke'], Ka: ['Ke'], Kat: ['Ke'] };

  // Dayan tuned to Sa in its playable range; bayan sits low.
  const dayanHz = sa => { let f = sa; while (f < 240) f *= 2; while (f >= 480) f /= 2; return f; };
  const bayanHz = sa => { let f = sa; while (f < 80) f *= 2; while (f >= 160) f /= 2; return f * 0.75; };

  // variant (0,1,2...) changes the tiny random details so repeated hits differ.
  function renderStroke(name, baseHz, sr, variant = 0) {
    const sp = STROKES[name];
    let s = (Math.imul(variant + 1, 0x9E3779B1) ^ 0x85EBCA6B) >>> 0 || 1;
    const rnd = () => ((s = (s * 1664525 + 1013904223) >>> 0) / 4294967296);
    for (let k = 0; k < 8; k++) rnd();                                   // decorrelate nearby seeds
    const len = Math.max(...sp.modes.map(m => m[2])) * 1.2 + 0.05, N = Math.floor(len * sr);
    const out = new Float32Array(N);
    const detune = Math.pow(2, (rnd() - 0.5) * 6 / 1200);              // +/-3 cents per hit
    const [gc, gt] = sp.glide;
    const glide = new Float32Array(N);
    for (let i = 0; i < N; i++) glide[i] = Math.pow(2, gc * Math.exp(-i / sr / gt) / 1200);
    for (const [ratio, amp, t60, split] of sp.modes) {
      const a0 = amp * (0.92 + 0.16 * rnd());
      // two close modes: the stronger rings a little longer than the weaker
      for (const [df, w, tm] of [[1, 0.6, 1], [1 + split, 0.4, 0.7]]) {   // stronger mode on pitch
        const f = baseHz * detune * ratio * df, r = Math.exp(-6.907755 / (t60 * tm * sr));
        if (f * Math.pow(2, gc / 1200) > 0.45 * sr) continue;
        let ph = rnd() * 0.3, env = a0 * w;
        for (let i = 0; i < N; i++) {
          out[i] += env * Math.sin(ph);
          ph += 2 * Math.PI * f * glide[i] / sr; env *= r;
          if (env < 1e-6) break;
        }
      }
    }
    for (const [type, nAmp, hz, q, nT] of sp.noise) {
      const dec = Math.exp(-1 / (nT * sr)); let e = nAmp;
      if (type === 'bp') {
        const w = 2 * Math.PI * Math.min(hz, 0.45 * sr) / sr, al = Math.sin(w) / (2 * q), a0 = 1 + al;
        const b0 = al / a0, b2 = -al / a0, a1 = -2 * Math.cos(w) / a0, a2 = (1 - al) / a0;
        let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (let i = 0; i < N && e > 1e-5; i++) {
          const x = rnd() * 2 - 1, y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
          x2 = x1; x1 = x; y2 = y1; y1 = y; out[i] += e * y * 3; e *= dec;
        }
      } else {                                         // one-pole low-pass thump
        const c = Math.exp(-2 * Math.PI * hz / sr); let y = 0;
        for (let i = 0; i < N && e > 1e-5; i++) { y = (1 - c) * (rnd() * 2 - 1) + c * y; out[i] += e * y * 6; e *= dec; }
      }
    }
    const atk = Math.floor(0.0008 * sr);               // 0.8 ms skin contact, no digital click
    for (let i = 0; i < atk; i++) out[i] *= i / atk;
    return out;
  }

  // Small room impulse response (stereo, ~0.9 s): early reflections, then a tail whose highs fade first.
  function roomIR(sr, seconds = 0.9, seed = 5) {
    let s = seed; const rnd = () => ((s = (s * 1664525 + 1013904223) >>> 0) / 4294967296);
    const N = Math.floor(seconds * sr), L = new Float32Array(N), R = new Float32Array(N);
    for (const ch of [L, R]) {
      let lp = 0;
      for (let i = Math.floor(0.008 * sr); i < N; i++) {
        const t = i / sr, c = Math.min(0.97, 0.2 + t * 1.6);   // darker as it decays
        lp = (1 - c) * (rnd() * 2 - 1) + c * lp;
        ch[i] = lp * Math.exp(-t / 0.22) * 2.2;
      }
      for (let k = 0; k < 6; k++) ch[Math.floor((0.006 + 0.03 * rnd()) * sr)] += 0.5 * (rnd() - 0.3);
    }
    return [L, R];
  }

  // ---------- taals ----------
  const TAALS = [
    { name: 'Teentaal', theka: 'Dha Dhin Dhin Dha Dha Dhin Dhin Dha Dha Tin Tin Ta Ta Dhin Dhin Dha',
      vibhag: [[0, 'X'], [4, '2'], [8, '0'], [12, '3']] },
    { name: 'Ektaal', theka: 'Dhin Dhin DhaGe TiRaKiTa Tu Na Kat Ta DhaGe TiRaKiTa Dhi Na',
      vibhag: [[0, 'X'], [2, '0'], [4, '2'], [6, '0'], [8, '3'], [10, '4']] },
    { name: 'Jhaptaal', theka: 'Dhi Na Dhi Dhi Na Ti Na Dhi Dhi Na',
      vibhag: [[0, 'X'], [2, '2'], [5, '0'], [7, '3']] },
    { name: 'Rupak', theka: 'Tin Tin Na Dhi Na Dhi Na',
      vibhag: [[0, '0'], [3, '1'], [5, '2']] },          // sam falls on khali
    { name: 'Dadra', theka: 'Dha Dhin Na Dha Tin Na', vibhag: [[0, 'X'], [3, '0']] },
    { name: 'Keharwa', theka: 'Dha Ge Na Ti Na Ka Dhi Na', vibhag: [[0, 'X'], [4, '0']] },
  ].map(t => {
    const matras = t.theka.split(' ');
    const events = [];
    matras.forEach((m, i) => {
      const parts = m.match(/[A-Z][a-z]*|-/g);
      parts.forEach((p, k) => {
        if (p === '-' || !BOLS[p]) return;
        events.push({ matra: i, pos: i + k / parts.length, bol: p, strokes: BOLS[p],
                      vel: i === 0 && k === 0 ? 1 : (k === 0 ? 0.9 : 0.7) });
      });
    });
    return { ...t, matras, beats: matras.length, events };
  });

  return { centsToRatio, ratioToCents, SWARA_CENTS, SWARA_NAME, parseNote, noteCents, noteHz, RAGAS,
           ragaSwaras, nearestSwara, FIRST, FIRST_ROLE, ROLE_RATIO, strings, gapSeconds, genPluck,
           STROKES, BOLS, dayanHz, bayanHz, renderStroke, roomIR, TAALS };
})();
if (typeof module !== 'undefined') module.exports = Core;
