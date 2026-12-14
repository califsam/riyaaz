// Node tests for web/src/core.js: tuning, ragas, taals, tanpura timing and pluck pitch.
const C = require('../src/core.js');
let fails = 0;
const check = (name, ok, detail = '') => { console.log(`${ok ? 'PASS' : 'FAIL'}  ${name.padEnd(36)} ${detail}`); if (!ok) fails++; };

// Pitch of a signal by FFT-free autocorrelation refinement: zero-crossing count is too coarse,
// so use a DFT scan around the expected frequency.
function pitchNear(x, sr, expect, a = 0.2, b = 2.0, h = 1) {
  const s = Math.floor(a * sr), e = Math.floor(b * sr);
  let best = 0, bestF = 0;
  for (let c = -30; c <= 30; c += 0.1) {
    const f = expect * h * Math.pow(2, c / 1200);
    let re = 0, im = 0;
    for (let i = s; i < e; i += 2) {
      const w = 0.5 - 0.5 * Math.cos(2 * Math.PI * (i - s) / (e - s));
      re += w * x[i] * Math.cos(2 * Math.PI * f * i / sr); im += w * x[i] * Math.sin(2 * Math.PI * f * i / sr);
    }
    const m = re * re + im * im; if (m > best) { best = m; bestF = f; }
  }
  return bestF / h;
}

// tuning
check('Pa = 3/2 of Sa', Math.abs(C.noteHz('P', 220) - 330.0) < 0.05, C.noteHz('P', 220).toFixed(2) + ' Hz');
check("Taar Sa = 2 x Sa", Math.abs(C.noteHz("S'", 220) - 440) < 1e-9);
check('Mandra Ni = 15/16 of Sa', Math.abs(C.noteHz('.N', 220) - 206.25) < 0.05, C.noteHz('.N', 220).toFixed(2) + ' Hz');
const darbari = C.RAGAS.find(r => r.name === 'Darbari Kanada');
check('Darbari Ga is ati-komal', C.noteCents('g', darbari) === 294 && C.noteCents('g') === 316);

// ragas: every note parses, aroha rises, avaroha falls, vadi/samvadi are in the raga
for (const r of C.RAGAS) {
  const up = r.arohaNotes.map(n => C.noteCents(n, r)), down = r.avarohaNotes.map(n => C.noteCents(n, r));
  const sw = C.ragaSwaras(r);
  const net = up[up.length - 1] - up[0] > 0 && down[0] - down[down.length - 1] > 0;
  const ends = r.arohaNotes.at(-1) === "S'" && r.avarohaNotes[0] === "S'" && r.avarohaNotes.at(-1) === 'S';
  check(`Raga ${r.name}`, net && ends && sw.includes(r.vadi) && sw.includes(r.samvadi),
        `${sw.join(' ')}  vadi ${r.vadi} samvadi ${r.samvadi}`);
}
const marwa = C.RAGAS.find(r => r.name === 'Marwa');
check('Marwa omits Pa, tanpura on Ni', !C.ragaSwaras(marwa).includes('P') && marwa.first === 'Ni');
const ns = C.nearestSwara(C.noteHz('G', 220) * C.centsToRatio(8), 220, C.RAGAS[0]);
check('Nearest swara: Ga +8 cents', ns.sw === 'G' && Math.abs(ns.offset - 8) < 0.01, JSON.stringify(ns));

// taals
const want = { Teentaal: 16, Ektaal: 12, Jhaptaal: 10, Rupak: 7, Dadra: 6, Keharwa: 8 };
for (const t of C.TAALS) check(`Taal ${t.name}`, t.beats === want[t.name] && t.events.every(e => e.strokes.length),
  `${t.beats} matras, ${t.events.length} strokes`);
const ek = C.TAALS.find(t => t.name === 'Ektaal');
check('Ektaal TiRaKiTa = 4 sub-strokes', ek.events.filter(e => e.matra === 3).map(e => e.pos).join() === '3,3.25,3.5,3.75');

// tanpura timing
const gaps5 = [0, 1, 2, 3].map(s => C.gapSeconds(s, 5, 4)), gaps6 = [0, 1, 2, 3].map(s => C.gapSeconds(s, 6, 3));
check('5-beat gaps (4 s cycle)', gaps5.join() === '0.8,0.8,0.8,1.6', gaps5.join(' '));
check('6-beat gaps (3 s cycle)', gaps6.join() === '0.5,0.5,0.5,1.5', gaps6.join(' '));
check('Cycle sums to cycle length', Math.abs(gaps6.reduce((a, b) => a + b) - 3) < 1e-12);

// pluck generation: pitch and speed
const sr = 44100;
let t0 = Date.now(); const pa = C.genPluck(165, sr, 8, 0.6, 3); const ms = Date.now() - t0;
const f = pitchNear(pa, sr, 165, 0.6, 2.5);
check('Placeholder Pa pluck pitch', Math.abs(C.ratioToCents(f / 165)) < 1.5, `${f.toFixed(2)} Hz (165.00)`);
check('Pluck generation time', ms < 4000, `${ms} ms for 8 s at 44.1 kHz`);
let pk = 0; for (const v of pa) pk = Math.max(pk, Math.abs(v));
check('Pluck level', Math.abs(pk - 0.7) < 1e-6);

// tabla: dayan pitch follows Sa
const dh = C.dayanHz(220);
// each hit varies by up to +/-3 cents on purpose; the average must sit on Sa
const errs = [0, 1, 2, 3, 4, 5].map(v => C.ratioToCents(pitchNear(C.renderStroke('Tun', dh, sr, v), sr, dh, 0.15, 0.8) / 440));
const mean = errs.reduce((a, b) => a + b) / errs.length;
check('Dayan tuned to Sa (A3 -> A4)', dh === 440 && Math.abs(mean) < 2 && errs.every(e => Math.abs(e) < 5),
      `hits ${errs.map(e => e.toFixed(1)).join(' ')} c, mean ${mean.toFixed(2)} c`);
const v0 = C.renderStroke('Na', dh, sr, 0), v1 = C.renderStroke('Na', dh, sr, 1);
let diff = 0; for (let i = 0; i < 4000; i++) diff += Math.abs(v0[i] - v1[i]);
check('Repeated hits differ', diff > 1, `sum |diff| ${diff.toFixed(1)} over first 4000 samples`);
const [irL, irR] = C.roomIR(sr);
let cross = 0, eL = 0, eR = 0; for (let i = 0; i < irL.length; i++) { cross += irL[i] * irR[i]; eL += irL[i] ** 2; eR += irR[i] ** 2; }
const corr = cross / Math.sqrt(eL * eR);
check('Room reverb is stereo', irL.length === Math.floor(0.9 * sr) && Math.abs(corr) < 0.2, `L/R correlation ${corr.toFixed(3)}`);
check('Dayan for C#3 Sa', Math.abs(C.dayanHz(138.59) - 277.18) < 0.01, C.dayanHz(138.59).toFixed(2) + ' Hz');
const na = C.renderStroke('Na', dh, sr); let nk = 0; for (const v of na) nk = Math.max(nk, Math.abs(v));
check('Na stroke renders', na.length > sr * 0.5 && nk > 0.5 && nk < 6, `peak ${nk.toFixed(2)}`);

console.log(fails ? `\n${fails} FAILED` : '\nall passed');
process.exit(fails ? 1 : 0);
