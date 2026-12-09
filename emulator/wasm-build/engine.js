const MATH = {sinf: Math.sin, logf: Math.log, expf: Math.exp, powf: Math.pow, tanhf: Math.tanh};

// The firmware's chords.c + synth.c, compiled to WebAssembly
function wrapWasm(inst) {
  const e = inst.exports, n = e.block_frames() * 2;
  return {
    kind: 'wasm',
    init: sr => e.init(sr),
    noteOn: x => e.note_on(x),
    render: () => new Int16Array(e.memory.buffer, e.render(), n),
    padNote: (r, t, p) => e.pad_note(r, t, p),
    typeFromRows: m => e.type_from_rows(m),
    name: (r, t) => {
      const b = new Uint8Array(e.memory.buffer); let s = '';
      for (let i = e.name(r, t); b[i]; i++) s += String.fromCharCode(b[i]);
      return s;
    }
  };
}

// Line-by-line JS copy of chords.c + synth.c, used only if WebAssembly is blocked
function makeJsEngine() {
  const WT = 256, VG = 0.25, MAXV = 16, DECAY = 2.0, ATT = 2.0, MV = 0.8, LOW = 50, BF = 128;
  const IV = [[0,4,7],[0,3,7],[0,4,7,10],[0,3,6],[0,4,7,11],[0,3,7,10],[0,4,8]];
  const COMBO = [0,0,1,3,2,4,5,6];
  const NN = ['C','Db','D','Eb','E','F','F#','G','Ab','A','Bb','B'], SUF = ['','m','7','dim','maj7','m7','aug'];
  const wave = new Float32Array(WT + 1), mix = new Float32Array(BF), out = new Int16Array(BF * 2);
  let voices = [], dm = 1, as = 1, sr = 44100;
  function init(rate) {
    sr = rate; const h = [1, .5, .3, .15, .08]; let pk = 0;
    for (let i = 0; i < WT; i++) {
      const x = 2 * Math.PI * i / WT; let v = 0;
      h.forEach((a, k) => v += a * Math.sin((k + 1) * x));
      wave[i] = v; pk = Math.max(pk, Math.abs(v));
    }
    for (let i = 0; i < WT; i++) wave[i] /= pk;
    wave[WT] = wave[0];
    dm = Math.fround(Math.exp(Math.fround(Math.fround(Math.log(0.001)) / Math.fround(DECAY * rate)))); as = Math.fround(1 / Math.fround(Math.fround(ATT * Math.fround(0.001)) * rate));
    voices = Array.from({length: MAXV}, () => ({active: false, att: false, note: 0, ph: 0, inc: 0, env: 0}));
  }
  function noteOn(n) {
    if (n < 0 || n > 127) return;
    let v = voices.find(x => x.active && x.note === n) || voices.find(x => !x.active);
    if (!v) v = voices.reduce((a, b) => b.env < a.env ? b : a);
    if (!v.active) { v.ph = 0; v.env = 0; }
    v.note = n; v.inc = Math.fround(Math.fround(Math.fround(440 * Math.fround(Math.pow(2, Math.fround((n - 69) / 12)))) * WT) / sr); v.att = true; v.active = true;
  }
  function render() {
    mix.fill(0);
    for (const v of voices) {
      if (!v.active) continue;
      for (let f = 0; f < BF; f++) {
        const p = v.ph | 0, fr = v.ph - p;
        mix[f] += (wave[p] + fr * (wave[p + 1] - wave[p])) * v.env;
        v.ph = Math.fround(v.ph + v.inc); if (v.ph >= WT) v.ph = Math.fround(v.ph - WT);
        if (v.att) { v.env = Math.fround(v.env + as); if (v.env >= 1) { v.env = 1; v.att = false; } }
        else { v.env = Math.fround(v.env * dm); if (v.env < 0.0005) { v.active = false; break; } }
      }
    }
    for (let f = 0; f < BF; f++) {
      const s = Math.trunc(Math.tanh(mix[f] * VG) * MV * 32767);
      out[2 * f] = s; out[2 * f + 1] = s;
    }
    return out;
  }
  function padNote(r, t, pad) {
    let found = -1;
    for (let n = LOW; n <= 127; n++) {
      if (IV[t].includes(((n - r) % 12 + 12) % 12) && ++found === pad) return n;
    }
    return -1;
  }
  return {kind: 'js', init, noteOn, render, padNote, typeFromRows: m => COMBO[m & 7], name: (r, t) => NN[r] + SUF[t]};
}
