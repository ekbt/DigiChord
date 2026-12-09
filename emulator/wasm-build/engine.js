const MATH = {sinf: Math.sin, logf: Math.log, expf: Math.exp, powf: Math.pow, tanhf: Math.tanh, fmaxf: Math.max};

// The firmware's chords.c + synth.c + sounds.c, compiled to WebAssembly
function wrapWasm(inst) {
  const e = inst.exports, n = e.block_frames() * 2;
  const str = p => { const b = new Uint8Array(e.memory.buffer); let s = ''; for (let i = p; b[i]; i++) s += String.fromCharCode(b[i]); return s; };
  return {
    kind: 'wasm',
    init: sr => e.init(sr),
    noteOn: x => e.note_on(x),
    render: () => new Int16Array(e.memory.buffer, e.render(), n),
    padNote: (r, t, p) => e.pad_note(r, t, p),
    typeFromRows: m => e.type_from_rows(m),
    name: (r, t) => str(e.name(r, t)),
    setSound: i => e.set_sound(i),
    soundCount: () => e.sound_count(),
    soundName: i => str(e.sound_name(i))
  };
}

// JS copy of chords.c + synth.c + sounds.c, used only if WebAssembly is blocked.
// It uses 32-bit float rounding (Math.fround) so it sounds the same as the ESP32.
function makeJsEngine() {
  const f = Math.fround;
  const WT = 256, VG = 0.25, MAXV = 16, MV = 0.8, LOW = 50, BF = 128, DEFAULT_SOUND = 0;
  const IV = [[0,4,7],[0,3,7],[0,4,7,10],[0,3,6],[0,4,7,11],[0,3,7,10],[0,4,8]];
  const COMBO = [0,0,1,3,2,4,5,6];
  const NN = ['C','Db','D','Eb','E','F','F#','G','Ab','A','Bb','B'], SUF = ['','m','7','dim','maj7','m7','aug'];
  // keep in sync with firmware/main/sounds.c
  const SOUNDS = [
    ['Harp',      [1,.5,.3,.15,.08,0,0,0],      [1,.25,.1,.03,0,0,0,0],      2,   2,   .6,   0,  0,   0,  1],
    ['Piano',     [1,.7,.45,.3,.2,.12,.08,.05], [1,.3,.1,.04,0,0,0,0],       1.5, 3.5, .35,  3,  0,   0,  .9],
    ['Guitar',    [1,.8,.6,.45,.35,.25,.18,.12],[1,.35,.12,.05,0,0,0,0],     1,   1.6, .18,  0,  0,   0,  .85],
    ['Keytar',    [1,.5,.33,.25,.2,.17,.14,.12],[1,.45,.28,.18,.12,.08,.05,.03], 8, 4,  2,    12, 5.5, 12, .7],
    ['Music Box', [1,0,.45,0,.3,0,0,.15],       [1,0,.1,0,.03,0,0,0],        1,   1.2, .3,   0,  0,   0,  .9],
    ['Organ',     [1,.8,.6,0,.4,0,0,.3],        [1,.8,.6,0,.4,0,0,.3],       15,  6,   10,   0,  6,   6,  .65],
    ['Strings',   [1,.55,.38,.28,.2,.15,.11,.08],[1,.4,.2,.1,.05,.02,0,0],   180, 5,   3,    9,  5,   8,  .7]
  ].map(a => ({name: a[0], bright: a[1].map(f), mellow: a[2].map(f), attack_ms: f(a[3]), decay_sec: f(a[4]),
               tone_sec: f(a[5]), detune_cents: f(a[6]), vibrato_hz: f(a[7]), vibrato_cents: f(a[8]), gain: f(a[9])}));
  const PI = f(Math.PI);
  const bright = new Float32Array(WT + 1), mellow = new Float32Array(WT + 1), mix = new Float32Array(BF), out = new Int16Array(BF * 2);
  let voices = [], sr = 44100, sound = 0, dm = 1, as = 1, tm = 1, det = 1, gain = 1, vstep = 0, vdepth = 0, lfo = 0;

  function table(t, h) {
    let pk = 0;
    for (let i = 0; i < WT; i++) {
      const x = f(f(f(2 * PI) * i) / WT); let v = 0;
      for (let k = 0; k < 8; k++) if (h[k] !== 0) v = f(v + f(h[k] * f(Math.sin(f((k + 1) * x)))));
      t[i] = v; if (Math.abs(v) > pk) pk = Math.abs(v);
    }
    if (pk > 0) for (let i = 0; i < WT; i++) t[i] = f(t[i] / pk);
    t[WT] = t[0];
  }
  function setSound(i) {
    if (i < 0 || i >= SOUNDS.length) i = 0;
    sound = i; const p = SOUNDS[i];
    table(bright, p.bright); table(mellow, p.mellow);
    dm = f(Math.exp(f(f(Math.log(f(0.001))) / f(p.decay_sec * sr))));
    as = f(1 / f(f(f(Math.max(p.attack_ms, f(0.1))) * f(0.001)) * sr));
    tm = f(Math.exp(f(f(-1) / f(f(Math.max(p.tone_sec, f(0.01))) * sr))));
    det = f(Math.pow(2, f(p.detune_cents / 1200)));
    gain = p.gain;
    vstep = f(f(f(f(2 * PI) * p.vibrato_hz) * BF) / sr);
    vdepth = f(f(f(p.vibrato_cents / 1200) * f(0.693147)));
  }
  function init(rate) {
    sr = f(rate); lfo = 0;
    voices = Array.from({length: MAXV}, () => ({active: false, att: false, note: 0, ph: 0, ph2: 0, inc: 0, env: 0, tone: 0}));
    setSound(DEFAULT_SOUND);
  }
  function noteOn(n) {
    if (n < 0 || n > 127) return;
    let v = voices.find(x => x.active && x.note === n) || voices.find(x => !x.active);
    if (!v) v = voices.reduce((a, b) => b.env < a.env ? b : a);
    if (!v.active) { v.ph = 0; v.ph2 = 0; v.env = 0; }
    v.note = n;
    v.inc = f(f(f(440 * f(Math.pow(2, f(f(n - 69) / 12)))) * WT) / sr);
    v.tone = 1; v.att = true; v.active = true;
  }
  const look = (t, ph) => { const p = ph | 0, fr = f(ph - p); return f(t[p] + f(fr * f(t[p + 1] - t[p]))); };
  function render() {
    mix.fill(0);
    let vib = 1;
    if (vdepth > 0) {
      vib = f(Math.exp(f(vdepth * f(Math.sin(lfo)))));
      lfo = f(lfo + vstep); if (lfo > f(2 * PI)) lfo = f(lfo - f(2 * PI));
    }
    const two = det !== 1;
    for (const v of voices) {
      if (!v.active) continue;
      const inc = f(v.inc * vib), inc2 = f(inc * det);
      for (let k = 0; k < BF; k++) {
        const b = look(bright, v.ph), m = look(mellow, v.ph);
        let s = f(m + f(v.tone * f(b - m)));
        v.ph = f(v.ph + inc); if (v.ph >= WT) v.ph = f(v.ph - WT);
        if (two) {
          const b2 = look(bright, v.ph2), m2 = look(mellow, v.ph2);
          s = f(f(0.5) * f(f(s + m2) + f(v.tone * f(b2 - m2))));
          v.ph2 = f(v.ph2 + inc2); if (v.ph2 >= WT) v.ph2 = f(v.ph2 - WT);
        }
        mix[k] = f(mix[k] + f(s * v.env));
        v.tone = f(v.tone * tm);
        if (v.att) { v.env = f(v.env + as); if (v.env >= 1) { v.env = 1; v.att = false; } }
        else { v.env = f(v.env * dm); if (v.env < f(0.0005)) { v.active = false; break; } }
      }
    }
    const g = f(VG * gain);
    for (let k = 0; k < BF; k++) {
      const s = Math.trunc(f(f(f(Math.tanh(f(mix[k] * g))) * f(MV)) * 32767));
      out[2 * k] = s; out[2 * k + 1] = s;
    }
    return out;
  }
  function padNote(r, t, pad) {
    let found = -1;
    for (let n = LOW; n <= 127; n++) if (IV[t].includes(((n - r) % 12 + 12) % 12) && ++found === pad) return n;
    return -1;
  }
  return {kind: 'js', init, noteOn, render, padNote, typeFromRows: m => COMBO[m & 7], name: (r, t) => NN[r] + SUF[t],
          setSound, soundCount: () => SOUNDS.length, soundName: i => (SOUNDS[i] || {name: '?'}).name};
}
