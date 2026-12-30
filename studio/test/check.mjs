// Runs the finished Studio page, exactly as shipped, with a real Web Audio
// renderer behind it: every instrument, drum kit, palette and mixer control,
// saved mixes, all nine worlds, and the WAV files the page exports.
//   npm ci && npm test            (add a page path to test another copy)
import fs from 'node:fs';
import {spawn} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import {JSDOM, VirtualConsole} from 'jsdom';
import {AudioContext, OfflineAudioContext} from 'node-web-audio-api';

const pagePath = process.argv[2] ?? fileURLToPath(new URL('../index.html', import.meta.url));
const part = process.argv[3];
if (!part) { // the parts don't depend on each other, so they run side by side
  const codes = await Promise.all(['page', 'voices0', 'voices1', 'wav0', 'wav1', 'wav2'].map(p => new Promise(done =>
    spawn(process.execPath, [fileURLToPath(import.meta.url), pagePath, p], {stdio: 'inherit'}).on('close', done))));
  const bad = codes.filter(Boolean).length;
  console.log(bad ? `FAIL in ${bad} of ${codes.length} parts` : 'PASS');
  process.exit(bad ? 1 : 0);
}
const share = +part.at(-1) || 0;
const html = fs.readFileSync(pagePath, 'utf8');
let failures = 0, passes = 0;
const check = (ok, what) => { ok ? ++passes : ++failures; if (!ok) console.log('FAIL', what); };
const section = name => console.log(`${name}: ${passes} passed so far, ${failures} failed`);
const wait = ms => new Promise(r => setTimeout(r, ms));

async function openPage(storage = {}) {
  const errors = [], blobs = [], frames = [];
  const out = new VirtualConsole();
  out.on('jsdomError', e => errors.push(e.message));
  out.on('error', (...a) => errors.push(a.join(' ')));
  const dom = new JSDOM(html, {
    runScripts: 'dangerously', pretendToBeVisual: true, url: 'https://studio.test/', virtualConsole: out,
    beforeParse(w) {
      Object.assign(w, {WebAssembly, OfflineAudioContext, ArrayBuffer, DataView, Uint8Array, Uint8ClampedArray,
        Uint32Array, Float32Array, ResizeObserver: class { observe() {} },
        ImageData: class { constructor(data, width, height) { Object.assign(this, {data, width, height}); } }});
      w.AudioContext = class extends AudioContext { constructor() { super({sinkId: {type: 'none'}}); } };
      w.fetch = () => { errors.push('the page used the network'); throw Error('offline'); };
      w.HTMLCanvasElement.prototype.getContext = () => new Proxy(
        {putImageData: i => frames.push({width: i.width, height: i.height, data: Buffer.from(i.data)})},
        {get: (t, k) => k in t ? t[k] : () => ({addColorStop() {}}), set: () => true});
      w.URL.createObjectURL = b => { blobs.push(b); return 'blob:studio-' + blobs.length; };
      w.URL.revokeObjectURL = () => {};
      w.HTMLAnchorElement.prototype.click = () => {};
      for (const [k, v] of Object.entries(storage)) w.localStorage.setItem(k, v);
    }});
  const w = dom.window, $ = id => w.document.getElementById(id);
  const input = (id, value, type = 'input') => { $(id).value = value; $(id).dispatchEvent(new w.Event(type)); };
  await wait(300);
  return {w, $, input, errors, blobs, frames};
}

const page = await openPage();
const {w, $, input} = page;
const db = x => 20 * Math.log10(Math.max(x, 1e-9));
const measure = (buffer, from = 0, to = buffer.duration) => {
  const l = buffer.getChannelData(0), r = buffer.getChannelData(1), rate = buffer.sampleRate;
  let peak = 0, sum = 0, left = 0, right = 0, mean = 0, finite = true;
  const a = Math.floor(from * rate), b = Math.min(l.length, Math.floor(to * rate));
  for (let i = a; i < b; ++i) {
    peak = Math.max(peak, Math.abs(l[i]), Math.abs(r[i]));
    left += l[i] ** 2; right += r[i] ** 2; mean += l[i] + r[i];
    if (!Number.isFinite(l[i] + r[i])) finite = false;
  }
  sum = left + right;
  return {peak, rms: Math.sqrt(sum / 2 / (b - a)), left: Math.sqrt(left / (b - a)), right: Math.sqrt(right / (b - a)),
    dc: Math.abs(mean / 2 / (b - a)), finite};
};
// Plays through the page's own synth, with nothing of the test's in the way.
async function play(channel, voice, {notes = [60], seconds = 3, hold = 1, settings = {}, others = {}} = {}) {
  const ctx = new OfflineAudioContext(2, Math.ceil(seconds * 44100), 44100);
  w.testCtx = ctx; w.testArgs = {channel, voice, notes, hold, settings, others};
  w.eval(`{const a=testArgs,s=new TerraSynth(testCtx,{volume:.7,room:0,delayTime:.32,feedback:.3,...a.settings});
    for(const [c,v] of Object.entries(a.others))s.setVoice(+c,v);
    s.setVoice(a.channel,{room:0,delay:0,...a.voice});s.message(0xb0|a.channel|74<<8|110<<16,0);
    a.notes.forEach((n,i)=>{s.message(0x90|a.channel|n<<8|100<<16,.1+i*a.hold);s.message(0x80|a.channel|n<<8,.1+(i+1)*a.hold-.02);});}`);
  return ctx.startRendering();
}
const spectrumSlope = b => { // share of energy in sample-to-sample change: brighter is larger
  const d = b.getChannelData(0); let e = 0, h = 0;
  for (let i = 1; i < d.length; ++i) { e += d[i] ** 2; h += (d[i] - d[i - 1]) ** 2; }
  return h / Math.max(e, 1e-12);
};

// ---- the page itself ----
check(!page.errors.length, 'page errors: ' + page.errors.join('; '));
check($('error').textContent === '', 'error box says ' + $('error').textContent);
check(page.frames.length && page.frames[0].width === 1600 && page.frames[0].height === 896, 'the world is drawn at once');
const instruments = [...$('patch0').options].map(o => o.value).filter(v => v !== 'native');
const kits = [...$('patch9').options].map(o => o.value);
const palettes = [...$('sound').options].map(o => o.value).filter(v => v !== 'custom');
check(instruments.length === 44, `44 instruments, found ${instruments.length}`);
check(kits.length === 8, `8 drum kits, found ${kits.length}`);
section('Page');

if (part.startsWith('voices')) {
// ---- every instrument and kit makes its own clean sound, and stops ----
const prints = new Map(), loud = [];
for (const [list, channel, notes] of [[['native', ...instruments], 0, null], [kits, 9, [36, 38, 42, 46]]])
  for (const patch of list.filter((_, i) => i % 2 === share)) {
    const group = w.eval(`instrumentPatches[${JSON.stringify(patch)}]?.group`);
    const b = await play(channel, {patch}, {notes: notes ?? [group === 'Basses' ? 40 : 60], seconds: notes ? 4 : 9, hold: notes ? .4 : 1});
    const on = measure(b, .1, notes ? 1.7 : 1.1), tail = measure(b, b.duration - .4);
    const name = (notes ? 'kit ' : 'instrument ') + patch;
    check(on.finite, name + ' has broken samples');
    check(db(on.rms) > -45, `${name} is nearly silent (${db(on.rms).toFixed(1)} dB)`);
    check(on.peak < .99, `${name} clips (${on.peak.toFixed(3)})`);
    check(on.dc < .02, `${name} sits off centre (${on.dc.toFixed(4)})`);
    check(db(tail.peak) < -60, `${name} never stops (${db(tail.peak).toFixed(1)} dB at the end)`);
    const print = [...b.getChannelData(0).subarray(4410, 48510)].filter((_, i) => i % 97 === 0).map(x => x.toFixed(4)).join();
    check(!prints.has(print), `${name} sounds the same as ${prints.get(print)}`);
    prints.set(print, name);
    if (!notes) loud.push([db(on.rms), patch]);
  }
loud.sort((a, b) => a[0] - b[0]);
console.log(`Loudness of one note: quietest ${loud[0][1]} ${loud[0][0].toFixed(1)} dB, loudest ${loud.at(-1)[1]} ${loud.at(-1)[0].toFixed(1)} dB`);
section('Instruments');
}

if (part === 'page') {

// ---- every mixer control does what its label says ----
const base = {patch: 'felt'}, rms = async (v, o) => measure(await play(0, v, o));
const plain = await rms(base);
check((await rms({...base, gain: 0})).peak < .002, 'gain 0 is silent');
check((await rms({...base, gain: 150})).rms > plain.rms * 1.2, 'gain 150 is louder');
const hardLeft = await rms({...base, pan: -100}), hardRight = await rms({...base, pan: 100});
check(hardLeft.left > hardLeft.right * 5 && hardRight.right > hardRight.left * 5, 'pan reaches both sides');
check(spectrumSlope(await play(0, {...base, tone: 100})) > spectrumSlope(await play(0, {...base, tone: -100})) * 1.5, 'tone goes from dark to bright');
const late = async (v, settings) => measure(await play(0, v, {hold: .2, seconds: 4, settings}), 1.6, 3).rms;
const dryTail = await late({...base, release: .25}, {room: 1});
check(await late({...base, release: .25, room: 100}, {room: 1}) > dryTail * 5, 'room send adds reverb');
check(await late({...base, release: .25, delay: 100}, {feedback: .6}) > dryTail * 5, 'echo send adds echoes');
check(measure(await play(0, {patch: 'orbit', attack: 4}), .1, .5).rms < measure(await play(0, {patch: 'orbit', attack: .25}), .1, .5).rms * .6, 'attack slows the start');
check(measure(await play(0, {patch: 'pipe', sustain: 0}, {hold: 2}), 1.7, 2).rms < measure(await play(0, {patch: 'pipe', sustain: 1}, {hold: 2}), 1.7, 2).rms * .5, 'sustain holds the note');
check(measure(await play(0, {patch: 'felt', decay: 4}, {hold: 2}), 1.4, 2).rms > measure(await play(0, {patch: 'felt', decay: .25}, {hold: 2}), 1.4, 2).rms * 1.5, 'decay lengthens the fall');
check(measure(await play(0, {patch: 'warm', release: 4}), 2, 3).rms > measure(await play(0, {patch: 'warm', release: .25}), 2, 3).rms * 3, 'release lengthens the end');
check((await rms({...base, muted: true})).peak < .002, 'mute silences');
check((await rms(base, {others: {1: {solo: true}}})).peak < .002, 'solo elsewhere silences the rest');
check((await rms({...base, solo: true})).rms > plain.rms * .8, 'solo keeps its own voice');
section('Mixer');

// ---- the controls on the page drive that mixer, and a mix survives ----
input('patch1', 'vibra', 'change'); input('mix-1-pan', '-40'); input('mix-1-gain', '120'); input('mix-9-delay', '33');
input('delayTime', '500'); $('mixMute2').click();
let mix = w.eval('studioSnapshot()');
check(mix.voices[1].patch === 'vibra' && mix.voices[1].pan === -40 && mix.voices[1].gain === 120 && mix.voices[9].delay === 33 &&
  mix.global.delayTime === 500 && mix.voices[2].muted, 'page controls reach the mix');
$('saveStudio').click();
const saved = w.localStorage.getItem('terrarium-listening-studio-v2');
$('exportStudio').click();
const exported = await page.blobs.at(-1).text();
const reopened = await openPage({'terrarium-listening-studio-v2': saved});
check(reopened.w.eval('JSON.stringify(studioSnapshot())') === JSON.stringify(mix), 'a saved mix comes back after reopening the page');
$('resetStudio').click();
check(w.eval('studioVoices[1].patch') === 'native', 'reset returns to native');
w.testMix = exported; w.eval('loadStudio(JSON.parse(testMix))');
check(w.eval('JSON.stringify(studioSnapshot())') === JSON.stringify(mix), 'an exported mix imports identically');
for (const bad of ['{}', '[]', 'null', '{"version":2}', '{"version":9,"voices":{}}'])
  { w.testMix = bad; check(w.eval('try{loadStudio(JSON.parse(testMix));false}catch(e){true}'), 'refuses the mix ' + bad); }
w.testMix = '{"version":2,"preset":"constructor","voices":{"0":{"patch":"__proto__","gain":1e9,"pan":"x"}},"global":{"feedback":99}}';
w.eval('loadStudio(JSON.parse(testMix))'); mix = w.eval('studioSnapshot()');
check(mix.voices[0].patch === 'native' && mix.voices[0].gain <= 150 && mix.voices[0].pan === 0 && mix.global.feedback <= 68, 'nonsense in a mix file is made safe');
reopened.w.close();
section('Saved mixes');

// ---- the living world ----
for (let b = 0; b < 9; ++b) {
  w.testBiome = b;
  const run = () => w.eval(`{const e=new VatEngine(wasmModule,992,testBiome);let n=[],on=0;for(let i=0;i<900;i++){const r=e.tick();n.push(...r.events);
    for(const v of r.events)if((v&240)===144&&(v>>>16&127))on++;}const f=e.frame(1);({events:n.join(),on,w:f.width,h:f.height,cell:e.inspect(3,4)})}`);
  const one = run(), two = run();
  check(one.on > 0, `world ${b} makes notes`);
  check(one.events === two.events, `world ${b} replays the same from its seed`);
  check(one.w === 200 && one.h === 112 && one.cell?.length === 24, `world ${b} can be drawn and inspected`);
}
section('Worlds');

// ---- playing live, to a sound card that isn't there ----
await (async () => {
  const {w, $, errors} = await openPage(), status = () => $('status').textContent;
  const heard = () => w.eval('(()=>{const b=new Float32Array(1024);synth.analyser.getFloatTimeDomainData(b);return Math.max(...b.map(Math.abs));})()');
  $('play').click(); let loudest = 0;
  for (let i = 0; i < 60; ++i) { await wait(50); if (status() === 'Listening') loudest = Math.max(loudest, heard()); }
  check(status() === 'Listening' && loudest > .003, `Start listening plays (${status()}, ${loudest.toFixed(4)})`);
  $('mute').click(); await wait(600); check(heard() < .0005, 'the main mute silences'); $('mute').click();
  $('play').click(); await wait(200); check(status() === 'Paused', 'pause pauses');
  $('play').click(); await wait(200); check(status() === 'Listening', 'resume resumes');
  $('stop').click(); await wait(400); check(status() === 'Stopped', 'stop stops');
  check(!errors.length && !$('error').textContent, 'errors while playing: ' + errors.join('; ') + $('error').textContent);
  w.close();
})();
section('Playing live');
}

// ---- WAV export, through the button ----
if (part.startsWith('wav')) {
async function exportWav(p) {
  p.$('exportWav').click();
  const start = Date.now();
  while (p.$('exportWav').disabled && Date.now() - start < 60000) await wait(50);
  check(/WAV ready/.test(p.$('exportStatus').textContent), 'export says ' + p.$('exportStatus').textContent);
  return Buffer.from(await p.blobs.at(-1).arrayBuffer());
}
const wavLevels = [];
for (const palette of palettes.filter((_, i) => i % 3 === share)) {
  input('sound', palette, 'change');
  const f = await exportWav(page);
  check(f.toString('latin1', 0, 4) === 'RIFF' && f.toString('latin1', 8, 16) === 'WAVEfmt ' && f.toString('latin1', 36, 40) === 'data', palette + ' WAV header');
  check(f.readUInt32LE(4) === f.length - 8 && f.readUInt32LE(40) === f.length - 44, palette + ' WAV sizes');
  check(f.readUInt16LE(22) === 2 && f.readUInt32LE(24) === 44100 && f.readUInt16LE(34) === 16 && (f.length - 44) / 176400 === 60, palette + ' WAV is 60 s of 16-bit stereo at 44.1 kHz');
  let peak = 0, sum = 0, silent = 0, longest = 0;
  for (let i = 44; i < f.length; i += 4) {
    const a = Math.max(Math.abs(f.readInt16LE(i)), Math.abs(f.readInt16LE(i + 2))) / 32768;
    peak = Math.max(peak, a); sum += a * a; silent = a < .0003 ? silent + 1 : 0; longest = Math.max(longest, silent);
  }
  const level = db(Math.sqrt(sum / ((f.length - 44) / 4)));
  check(peak < .99, `${palette} export clips (${peak.toFixed(3)})`);
  check(level > -40, `${palette} export is very quiet (${level.toFixed(1)} dB)`);
  wavLevels.push(`${palette} ${level.toFixed(1)} dB, peak ${db(peak).toFixed(1)}, longest silence ${(longest / 44100).toFixed(1)} s`);
  if (palette === 'native') {
    // A finished note is cleared away when the browser gets to it, which can move
    // a few samples by one step out of 32,768. Anything more is a real difference.
    const again = await exportWav(page); let moved = 0, most = 0;
    for (let i = 44; i < f.length; i += 2) { const d = Math.abs(f.readInt16LE(i) - again.readInt16LE(i)); moved += d > 0; most = Math.max(most, d); }
    check(again.length === f.length && most <= 1 && moved < 500, `the same settings export the same sound (${moved} samples moved, by up to ${most})`);
  }
}
console.log(wavLevels.join('\n'));
if (share === 2) { // a muted part must not reach the file, not even its first note
  for (const c of w.eval('voiceChannels')) $('mixMute' + c).click();
  const f = await exportWav(page);
  check(f.subarray(44).every(x => x === 0), 'a fully muted mix exports silence');
}
section('WAV export');
}
check(!page.errors.length, 'errors while in use: ' + page.errors.join('; '));
w.close();
console.log(failures ? `${part}: FAIL ${failures} of ${failures + passes} checks` : `${part}: PASS all ${passes} checks`);
process.exit(failures ? 1 : 0);
