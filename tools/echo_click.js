'use strict';
// echo_click.js: makes sound/echo_click.wav, the Alien's click in her echo mode (avpx/game/player/echo_sense.h), from plain sums: no recording, nothing
// from anywhere else, the same file every time. Written 2026-12-03 for the AvP port.
//   node tools/echo_click.js
// It writes package-files/sound/echo_click.wav in this repository, found from where this script is, and takes no folder from outside, so
// nothing it's given can point the write anywhere else. The package carries that file to the game folder's sound folder (package-files/
// SHA256SUMS.txt names its hash). Anyone may put their own click there instead: the game reads it as it reads any sound (a 16-bit or 8-bit
// WAV, checked before it's used).
//
// What it sounds like: a creepy dolphin finding its way. A train of nine short high clicks, each a burst of a high note and a hiss, coming
// faster as it goes (14 ms apart down to 7: closing in), swelling and then fading, over a low creak, as a door's hinge, under it all.
const fs = require('fs');
const path = require('path');

if (process.argv.length > 2) {
  console.log('It takes nothing: node tools/echo_click.js writes package-files/sound/echo_click.wav');
  process.exit(2);
}

const kRate = 22050;          // samples a second
const kLong = 0.26;           // seconds in all
const kClicks = 9;
const kFirstApart = 0.014;    // seconds between the first two clicks
const kLastApart = 0.007;     // and between the last two
const kClickLong = 0.0016;    // each click's length
const kCreakHz = 170;         // the low creak's note
const kCreakShare = 0.22;     // and how loud it is beside the clicks

// The same "random" hiss every time: a plain sum that walks through numbers in a fixed order
let walk = 12345;
function hiss() {
  walk = (walk * 1103515245 + 12345) >>> 0;
  return ((walk >>> 8) & 0xffff) / 32768 - 1;
}

const count = Math.round(kRate * kLong);
const sound = new Float64Array(count);

// The clicks
let at = 0.02;

for (let c = 0; c < kClicks; c++) {
  const swell = Math.sin(Math.PI * (c + 0.5) / kClicks);       // the train swells and fades
  const note = 5600 + 900 * Math.sin(c * 1.7);                   // each click a little different
  const from = Math.round(at * kRate);
  const to = Math.min(count, from + Math.round(kClickLong * kRate) * 3);

  for (let i = from; i < to; i++) {
    const t = (i - from) / kRate;
    const fade = Math.exp(-t / (kClickLong / 3));
    sound[i] += swell * fade * (0.75 * Math.sin(2 * Math.PI * note * t) + 0.35 * hiss());
  }

  at += kFirstApart + (kLastApart - kFirstApart) * (c / (kClicks - 1));
}

// The creak under it: short low pulses, as a hinge, rising and falling with the clicks
for (let i = 0; i < count; i++) {
  const t = i / kRate;
  const shape = Math.sin(Math.PI * Math.min(1, t / kLong));
  const pulse = (t * kCreakHz) % 1;
  sound[i] += kCreakShare * shape * (pulse < 0.2 ? Math.sin(Math.PI * pulse / 0.2) : 0) * (0.6 + 0.4 * hiss());
}

// To a little under full loudness, 16-bit numbers
let loudest = 0;
for (let i = 0; i < count; i++) loudest = Math.max(loudest, Math.abs(sound[i]));
const scale = loudest > 0 ? 0.7 / loudest : 0;

const data = Buffer.alloc(count * 2);
for (let i = 0; i < count; i++) data.writeInt16LE(Math.round(Math.max(-1, Math.min(1, sound[i] * scale)) * 32767), i * 2);

// A plain WAV: 'RIFF', the format (PCM, one channel, kRate, 16 bits) and the data
const header = Buffer.alloc(44);
header.write('RIFF', 0, 'ascii');
header.writeUInt32LE(36 + data.length, 4);
header.write('WAVE', 8, 'ascii');
header.write('fmt ', 12, 'ascii');
header.writeUInt32LE(16, 16);
header.writeUInt16LE(1, 20);            // PCM
header.writeUInt16LE(1, 22);            // one channel
header.writeUInt32LE(kRate, 24);
header.writeUInt32LE(kRate * 2, 28);    // bytes a second
header.writeUInt16LE(2, 32);            // bytes a sample
header.writeUInt16LE(16, 34);           // bits a sample
header.write('data', 36, 'ascii');
header.writeUInt32LE(data.length, 40);

const out = path.join(__dirname, '..', 'package-files', 'sound');
fs.mkdirSync(out, { recursive: true });
fs.writeFileSync(path.join(out, 'echo_click.wav'), Buffer.concat([header, data]));
console.log('echo_click.wav: ' + count + ' samples, ' + kLong + ' s, written to ' + out);
