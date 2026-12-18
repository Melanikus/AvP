// compare-common.js: what sim-compare.js and picture-compare.js share. Written 2026-12-15 for the AvP port.
//
// Both tools read what another run left behind: a log or a picture made on another machine, on another operating system (Windows or Linux), or
// copied badly on the way. None of it is trusted until it's been checked (the third Tao: input is hostile). Three things live here for that:
//
//   1. CheckedPath. A file or folder named on the command line is checked one part at a time, and the path is made again from the checked parts
//      alone (the way tools/hudson/run-folders.js does it), so nothing typed can lead the tool to a device, a stream or a name it didn't mean.
//      A Windows tool reads a Linux run through \\wsl.localhost\<distribution>\..., a Linux tool reads a Windows run through /mnt/c/...: both
//      are plain paths, so the same checks serve both.
//   2. ReadLines. A text file read in blocks, so that a huge or hostile one can't use up the memory.
//   3. DecodePng and EncodePng. A PNG picture is read only after every size, count and checksum in it has been checked, and written again for
//      the difference pictures. Only 8-bit RGB and RGBA pictures that aren't interlaced are read: those are the ones the game and our own
//      writers make.
//
// Everything that is refused throws a Refused, whose message says why in plain words. A refusal is never turned into "no difference".
'use strict';
const fs = require('fs');
const zlib = require('zlib');
const nodePath = require('path');

class Refused extends Error {
  constructor(message) {
    super(message);
    this.name = 'Refused';
  }
}

const kMostLogBytes = 1024 * 1024 * 1024;    // a log bigger than this isn't read
const kMostLineLength = 64 * 1024;           // a line longer than this is dropped (no line we look for is anywhere near it)
const kMostPictureBytes = 128 * 1024 * 1024; // a picture file bigger than this isn't read
const kMostPictureSide = 16384;              // width or height
const kMostPicturePixels = 40 * 1000 * 1000; // width times height
const kMostNames = 20000;                    // names in one folder

// ------------------------------------------------------------------------------------------------------------------------------------------
// 1. PATHS

// One part of a path (a folder's or a file's name): letters, digits, space and . _ - ( ) + , ' ~ $ @ # = &. So no ':' (a Windows stream or a
// drive in the wrong place), no '*' or '?', no quote, no control character, and no '/' or '\' (that's the end of a part).
const kPartOk = /^[A-Za-z0-9 ._()+,'~$@#=&-]{1,200}$/;
// Windows' own device names: they open a device, not a file, whatever folder they're said to be in
const kDeviceName = /^(con|prn|aux|nul|com[1-9]|lpt[1-9])(\..*)?$/i;
// The start of a Windows path: a drive ("C:\"), or a network share ("\\server\share\", which is also how WSL's files look from Windows)
const kDriveRoot = /^[A-Za-z]:\\$/;
const kShareRoot = /^\\\\[A-Za-z0-9][A-Za-z0-9._$-]{0,99}\\[A-Za-z0-9][A-Za-z0-9._$ -]{0,99}\\?$/;

function partOk(name) {
  return typeof name === 'string' && kPartOk.test(name) && name !== '.' && name !== '..' && !/[ .]$/.test(name) && !kDeviceName.test(name);
}

// The path made again from its checked parts, or a Refused that says which part isn't one. lib says which kind of path it is
// (path.win32 or path.posix); the tools leave it out and get the kind of the machine they run on, the tests give both.
function checkedPath(given, lib) {
  const where = lib || nodePath;

  if (typeof given !== 'string' || given.length === 0 || given.length > 1024 || /[\u0000-\u001f]/.test(given)) {
    throw new Refused('a path has to be 1 to 1024 letters long, with no control characters in it');
  }

  const whole = where.resolve(given);
  const root = where.parse(whole).root;
  const windows = where.sep === '\\';

  if (windows ? !(kDriveRoot.test(root) || kShareRoot.test(root)) : root !== '/') {
    throw new Refused(`${given}: its start (${root}) isn't a drive, a share or / that this tool reads from`);
  }

  const parts = whole.slice(root.length).split(where.sep).filter((part) => part !== '');

  if (parts.length === 0) {
    throw new Refused(`${given}: that is a whole drive or share, name a folder or file in it`);
  }

  for (const part of parts) {
    if (!partOk(part)) {
      throw new Refused(`${given}: the part "${part.slice(0, 60)}" isn't a name this tool reads (letters, digits, space and . _ - ( ) + , ' ~ $ @ # = & only, no trailing . or space, no device name)`);
    }
  }

  return where.join(root, ...parts.map((part) => where.basename(part)));
}

// What a checked path is. A link is not followed where it could be put by whoever made the run: as the file or folder named, or as an entry inside a
// folder that was named (a link there could point anywhere, so the real file or folder has to be named). The folders of the path a person types are
// theirs, and are not looked at one by one.
function look(file) {
  let found;

  try {
    found = fs.lstatSync(file);
  } catch (error) {
    throw new Refused(`${file}: not found or can't be read (${error.code || 'error'})`);
  }

  if (found.isSymbolicLink()) {
    throw new Refused(`${file} is a link: name the real file or folder`);
  }

  return { isFile: found.isFile(), isDir: found.isDirectory(), size: found.size, mtimeMs: found.mtimeMs };
}

// The names in a folder, sorted, and how many it had in all. Names that aren't ones this tool reads (see partOk) are left out.
function listDir(folder) {
  let names;

  try {
    names = fs.readdirSync(folder);
  } catch (error) {
    throw new Refused(`${folder}: the folder can't be listed (${error.code || 'error'})`);
  }

  if (names.length > kMostNames) {
    throw new Refused(`${folder} holds ${names.length} names; more than ${kMostNames} isn't read`);
  }

  return { names: names.filter(partOk).sort(), left: names.filter((name) => !partOk(name)).length };
}

// A folder the tool writes into, made if it isn't there. Only a name this tool made up is ever written inside it (writeInFolder).
function outFolder(given) {
  const folder = checkedPath(given);

  try {
    fs.mkdirSync(folder, { recursive: true });
  } catch (error) {
    throw new Refused(`${folder}: the folder can't be made (${error.code || 'error'})`);
  }

  if (!look(folder).isDir) {
    throw new Refused(`${folder} isn't a folder`);
  }

  return folder;
}

// One file in an out folder, by a name the tool made (letters, digits, '.', '_' and '-' only). It replaces an older one of that name, but not a link.
function writeInFolder(folder, name, bytes) {
  if (!/^[A-Za-z0-9._-]{1,150}$/.test(name) || name === '.' || name === '..') {
    throw new Refused(`the tool made up a file name it won't write: ${name}`);
  }

  const file = nodePath.join(folder, name);
  let found = null;

  try {
    found = fs.lstatSync(file);
  } catch (error) {
    found = null;
  }

  if (found && !found.isFile()) {
    throw new Refused(`${file} exists and isn't a plain file, so it isn't written over`);
  }

  fs.writeFileSync(file, bytes);
  return file;
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// 2. TEXT FILES

// Calls onLine(text) for each line of a text file, read in blocks of 1 MiB. A line ends at a line feed, and a carriage return before it is dropped,
// so a log made on Windows and one made on Linux read alike. The bytes are read as Latin-1 (every byte a letter), so no byte can make a read fail.
// A line longer than kMostLineLength is skipped whole. Gives back how many lines and bytes there were.
function readLines(file, onLine, mostBytes) {
  const most = mostBytes || kMostLogBytes;
  let fd;

  try {
    fd = fs.openSync(file, 'r');
  } catch (error) {
    throw new Refused(`${file}: can't be opened (${error.code || 'error'})`);
  }

  try {
    const found = fs.fstatSync(fd);

    if (!found.isFile()) {
      throw new Refused(`${file} isn't a plain file`);
    }

    if (found.size > most) {
      throw new Refused(`${file} is ${found.size} bytes: a text file over ${most} isn't read`);
    }

    const block = Buffer.alloc(1024 * 1024);
    let pending = '';
    let dropping = false;   // inside a line that was too long: everything up to its line feed is skipped
    let lines = 0;
    let position = 0;
    let got;

    const give = (text) => {
      lines++;
      onLine(text.endsWith('\r') ? text.slice(0, -1) : text);
    };

    const readBlock = () => {
      try {
        return fs.readSync(fd, block, 0, block.length, position);
      } catch (error) {
        throw new Refused(`${file}: the read failed at byte ${position} (${error.code || 'error'})`);
      }
    };

    while ((got = readBlock()) > 0) {
      position += got;
      const pieces = (pending + block.toString('latin1', 0, got)).split('\n');
      pending = pieces.pop();

      for (const piece of pieces) {
        if (dropping) {
          dropping = false;   // this piece was the end of the long line
        } else if (piece.length > kMostLineLength) {
          lines++;
        } else {
          give(piece);
        }
      }

      if (pending.length > kMostLineLength) {
        pending = '';
        dropping = true;
        lines++;
      }
    }

    if (pending !== '' && !dropping) {
      give(pending);
    }

    return { lines, bytes: position };
  } finally {
    fs.closeSync(fd);
  }
}

// ------------------------------------------------------------------------------------------------------------------------------------------
// 3. PNG PICTURES

const kPngStart = Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);

// The table of the PNG checksum (CRC-32, the same one zip files use), made once
const kCrcTable = (() => {
  const table = new Uint32Array(256);

  for (let n = 0; n < 256; n++) {
    let c = n;

    for (let k = 0; k < 8; k++) {
      c = (c & 1) ? (0xedb88320 ^ (c >>> 1)) : (c >>> 1);
    }

    table[n] = c >>> 0;
  }

  return table;
})();

function crc32(bytes, from, to) {
  let c = 0xffffffff;

  for (let i = from; i < to; i++) {
    c = kCrcTable[(c ^ bytes[i]) & 0xff] ^ (c >>> 8);
  }

  return (c ^ 0xffffffff) >>> 0;
}

// A picture from the bytes of a PNG file, as { width, height, bpp, data }: bpp is 3 (red, green, blue) or 4 (and alpha), data holds the rows
// one after another. Every chunk's length and checksum is checked, the picture has to be whole (it ends with IEND), the size is limited before
// anything is made that big, and the unpacked data has to be exactly the size the header says.
function decodePng(bytes, label) {
  const what = label || 'the picture';

  if (bytes.length < 8 + 25 + 12 || !bytes.subarray(0, 8).equals(kPngStart)) {
    throw new Refused(`${what} isn't a PNG picture`);
  }

  let at = 8;
  let header = null;
  let ended = false;
  const data = [];
  let dataBytes = 0;

  while (at + 12 <= bytes.length) {
    const length = bytes.readUInt32BE(at);

    if (length > 0x7fffffff || at + 12 + length > bytes.length) {
      throw new Refused(`${what} is cut short (a chunk runs past the end of the file)`);
    }

    const kind = bytes.toString('latin1', at + 4, at + 8);

    if (crc32(bytes, at + 4, at + 8 + length) !== bytes.readUInt32BE(at + 8 + length)) {
      throw new Refused(`${what} is damaged (the ${kind} chunk's checksum is wrong)`);
    }

    if (header === null && kind !== 'IHDR') {
      throw new Refused(`${what} doesn't start with its header chunk`);
    }

    if (kind === 'IHDR') {
      if (header !== null || length !== 13) {
        throw new Refused(`${what} has a header chunk that isn't right`);
      }

      header = {
        width: bytes.readUInt32BE(at + 8), height: bytes.readUInt32BE(at + 12), depth: bytes[at + 16], type: bytes[at + 17],
        compression: bytes[at + 18], filter: bytes[at + 19], interlace: bytes[at + 20]
      };
    } else if (kind === 'IDAT') {
      dataBytes += length;

      if (dataBytes > kMostPictureBytes) {
        throw new Refused(`${what} holds more picture data than is read`);
      }

      data.push(bytes.subarray(at + 8, at + 8 + length));
    } else if (kind === 'IEND') {
      ended = true;
      break;
    } else if (kind !== 'PLTE' && (kind.charCodeAt(0) & 0x20) === 0) {
      // A first letter in capitals is a chunk a reader must understand. None of ours is one that isn't read here.
      throw new Refused(`${what} has a ${kind} chunk this tool doesn't read`);
    }

    at += 12 + length;
  }

  if (header === null || !ended) {
    throw new Refused(`${what} is cut short (it has no end chunk)`);
  }

  if (header.depth !== 8 || (header.type !== 2 && header.type !== 6) || header.interlace !== 0 || header.compression !== 0 || header.filter !== 0) {
    throw new Refused(`${what} isn't 8-bit RGB or RGBA without interlacing (depth ${header.depth}, type ${header.type}, interlace ${header.interlace}), the only kind read`);
  }

  const { width, height } = header;

  if (width < 1 || height < 1 || width > kMostPictureSide || height > kMostPictureSide || width * height > kMostPicturePixels) {
    throw new Refused(`${what} says it is ${width} x ${height} pixels, more than is read (${kMostPictureSide} on a side, ${kMostPicturePixels} in all)`);
  }

  const bpp = header.type === 6 ? 4 : 3;
  const stride = width * bpp;
  const wanted = height * (stride + 1);
  let raw;

  try {
    raw = zlib.inflateSync(Buffer.concat(data), { maxOutputLength: wanted + 1 });
  } catch (error) {
    throw new Refused(`${what}'s picture data can't be unpacked (${error.code || error.message})`);
  }

  if (raw.length !== wanted) {
    throw new Refused(`${what}'s picture data is ${raw.length} bytes, but ${width} x ${height} needs ${wanted}`);
  }

  const out = Buffer.alloc(height * stride);

  for (let y = 0; y < height; y++) {
    const kind = raw[y * (stride + 1)];
    const from = y * (stride + 1) + 1;
    const to = y * stride;

    if (kind > 4) {
      throw new Refused(`${what} has a row (${y}) with a filter number (${kind}) that doesn't exist`);
    }

    for (let x = 0; x < stride; x++) {
      const left = x >= bpp ? out[to + x - bpp] : 0;
      const up = y > 0 ? out[to - stride + x] : 0;
      const upLeft = x >= bpp && y > 0 ? out[to - stride + x - bpp] : 0;
      let value = raw[from + x];

      if (kind === 1) {
        value += left;
      } else if (kind === 2) {
        value += up;
      } else if (kind === 3) {
        value += (left + up) >> 1;
      } else if (kind === 4) {
        const guess = left + up - upLeft;
        const nearLeft = Math.abs(guess - left);
        const nearUp = Math.abs(guess - up);
        const nearUpLeft = Math.abs(guess - upLeft);
        value += (nearLeft <= nearUp && nearLeft <= nearUpLeft) ? left : (nearUp <= nearUpLeft ? up : upLeft);
      }

      out[to + x] = value & 0xff;
    }
  }

  return { width, height, bpp, data: out };
}

// A picture file, read and checked
function readPng(file) {
  let fd;

  try {
    fd = fs.openSync(file, 'r');
  } catch (error) {
    throw new Refused(`${file}: can't be opened (${error.code || 'error'})`);
  }

  try {
    const found = fs.fstatSync(fd);

    if (!found.isFile()) {
      throw new Refused(`${file} isn't a plain file`);
    }

    if (found.size > kMostPictureBytes) {
      throw new Refused(`${file} is ${found.size} bytes: a picture over ${kMostPictureBytes} isn't read`);
    }

    const bytes = Buffer.alloc(found.size);
    let got = 0;

    while (got < bytes.length) {
      let more;

      try {
        more = fs.readSync(fd, bytes, got, bytes.length - got, got);
      } catch (error) {
        throw new Refused(`${file}: the read failed at byte ${got} (${error.code || 'error'})`);
      }

      if (more <= 0) {
        break;
      }

      got += more;
    }

    return decodePng(bytes.subarray(0, got), file);
  } finally {
    fs.closeSync(fd);
  }
}

function chunk(kind, body) {
  const out = Buffer.alloc(12 + body.length);
  out.writeUInt32BE(body.length, 0);
  out.write(kind, 4, 'latin1');
  body.copy(out, 8);
  out.writeUInt32BE(crc32(out, 4, 8 + body.length), 8 + body.length);
  return out;
}

// The bytes of a PNG file for a picture of width x height pixels with bpp (3 or 4) bytes a pixel, every row stored as it is (filter 0)
function encodePng(width, height, bpp, pixels) {
  if (!(bpp === 3 || bpp === 4) || pixels.length !== width * height * bpp) {
    throw new Refused('encodePng: the pixels aren\'t the size of the picture');
  }

  const stride = width * bpp;
  const raw = Buffer.alloc(height * (stride + 1));

  for (let y = 0; y < height; y++) {
    pixels.copy(raw, y * (stride + 1) + 1, y * stride, (y + 1) * stride);
  }

  const header = Buffer.alloc(13);
  header.writeUInt32BE(width, 0);
  header.writeUInt32BE(height, 4);
  header[8] = 8;
  header[9] = bpp === 4 ? 6 : 2;

  return Buffer.concat([kPngStart, chunk('IHDR', header), chunk('IDAT', zlib.deflateSync(raw, { level: 6 })), chunk('IEND', Buffer.alloc(0))]);
}

module.exports = {
  Refused, partOk, checkedPath, look, listDir, outFolder, writeInFolder, readLines, decodePng, readPng, encodePng, crc32,
  kMostLineLength
};
