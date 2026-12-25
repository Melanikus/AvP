// gen-tripwire.js: makes avpx/renderer/direct3d9/render_tripwire_device.h, stand-ins for a card that refuses everything, from the Windows SDK's own declarations
// in d3d9.h, so no method is missed and none is made up. Written 2026-12-03 for the AvP port. Modified 2026-12-03 for the AvP port: a
// texture's stand-in too (IDirect3DTexture9), for a test whose card makes a picture and then won't lock it.
//
//   node tools/gen-tripwire.js 10.0.26100.0        (the Windows SDK's version: the one under Windows Kits\10\Include)
//
// Two classes: TripwireDevice (IDirect3DDevice9) and TripwireTexture (IDirect3DTexture9). Each method: counted (Tripwire_Note for the
// device, Tripwire_NoteTexture for the texture: which method, and its caller's return address), every interface out-pointer set to null, a
// Get method's struct or single DWORD out-parameter zeroed, and a failure returned (D3DERR_INVALIDCALL), so code that checks never reads
// garbage. A parameter the SDK leaves unnamed gets a name (unnamed<n>), so the body can mark it used. A test that wants one method to do
// something else derives from the class and gives that method its own body. Above each part it writes (the call names, each class, each
// method) goes a comment that says what the part is, so the header explains itself.
//
// WHAT IT READS AND WRITES, and nothing else: it's given only the SDK's version, held to the form Microsoft numbers it with, and the path is
// made from the SDK's own folder and that number alone (so nothing typed can lead it elsewhere); it writes only its one header, beside it in
// the repository.
const fs = require('fs');
const path = require('path');
const kKitsInclude = 'C:\\Program Files (x86)\\Windows Kits\\10\\Include';
const kVersion = /^10\.0\.[0-9]{5}\.[0-9]{1,3}$/;
const given = process.argv[2];
if (typeof given !== 'string' || !kVersion.test(given)) {
  throw new Error('give the Windows SDK\'s version, like 10.0.26100.0');
}
const version = path.basename(given);
const header = path.join(kKitsInclude, version, 'shared', 'd3d9.h');
const out = path.join(__dirname, '..', 'avpx', 'renderer', 'direct3d9', 'render_tripwire_device.h');
const h = fs.readFileSync(header, 'utf8').replace(/\r/g, '');

// One interface's methods, in the order d3d9.h declares them (each interface there lists its inherited methods too)
function readInterface(declaration) {
  const start = h.indexOf(declaration);
  const end = h.indexOf('\n};', start);
  if (start < 0 || end < 0) {
    throw new Error(declaration + ' not found');
  }
  const body = h.slice(start, end);

  // One method a declaration: STDMETHOD(Name)(THIS_ params) PURE; or STDMETHOD_(Type,Name)(THIS) PURE;, possibly over several lines
  const decls = body.replace(/\s+/g, ' ').match(/STDMETHOD_?\([^)]*\)\s*\([^;]*\)\s*PURE;/g);
  return decls.map((d) => {
    const m = d.match(/^STDMETHOD(_?)\(([^)]*)\)\s*\((.*)\)\s*PURE;$/);
    if (!m) {
      throw new Error('unread: ' + d);
    }
    let type = 'HRESULT';
    let name = m[2].trim();
    if (m[1] === '_') {
      const parts = m[2].split(',');
      type = parts[0].trim();
      name = parts[1].trim();
    }
    const raw = m[3].trim();
    let params = [];
    if (raw !== 'THIS') {
      const list = raw.replace(/^THIS_\s*/, '');
      params = list.split(',').map((p) => p.trim()).filter(Boolean).map((p, k) => {
        // A parameter the SDK leaves unnamed (MultiplyTransform's two): a bare type, or one ending in *
        if (/\*$/.test(p) || !/\s/.test(p)) {
          return { type: p, name: 'unnamed' + k };
        }
        const pm = p.match(/^(.*?)([A-Za-z_][A-Za-z0-9_]*)$/);
        if (!pm) {
          throw new Error('param unread in ' + name + ': ' + p);
        }
        return { type: pm[1].trim(), name: pm[2] };
      });
    }
    return { name, type, params };
  });
}

// What a method that refuses gives back, by its return type
const kRefusal = {
  HRESULT: 'D3DERR_INVALIDCALL',
  ULONG: '1',
  UINT: '0',
  DWORD: '0',
  BOOL: 'FALSE',
  float: '0.0f',
  D3DRESOURCETYPE: 'D3DRTYPE_TEXTURE',
  D3DTEXTUREFILTERTYPE: 'D3DTEXF_NONE',
};

const structOut = /^(D3D[A-Z0-9_]+|RECT|PALETTEENTRY)\s*\*$/;

// One stand-in class: its call count, its methods' names, and each method's body
function writeClass(lines, className, baseName, methods, note, namesName, countName) {
  lines.push('#define ' + countName + ' ' + methods.length);
  lines.push('');
  lines.push('// ' + namesName + ': the name of each counted call, by the number ' + note + ' is given for it');
  lines.push('static const char *const ' + namesName + '[' + countName + '] =');
  lines.push('{');
  methods.forEach((m, i) => lines.push('\t"' + m.name + '"' + (i < methods.length - 1 ? ',' : '')));
  lines.push('};');
  lines.push('');
  lines.push('// ' + className + ': a stand-in ' + baseName + ' whose every method is counted (' + note + ') and refused');
  lines.push('class ' + className + ' : public ' + baseName);
  lines.push('{');
  lines.push('public:');

  methods.forEach((m, i) => {
    const sig = m.params.map((p) => p.type + ' ' + p.name).join(', ');
    const decl = m.type === 'HRESULT' ? 'STDMETHOD(' + m.name + ')(' + sig + ')' : 'STDMETHOD_(' + m.type + ', ' + m.name + ')(' + sig + ')';
    const lines2 = ['\t\t' + note + '(' + i + ', _ReturnAddress());'];
    const isGet = /^Get/.test(m.name);
    const touched = new Set();
    const nulled = [];   // the out-pointers set to null, and the out-parameters zeroed, for the method's own comment
    const zeroed = [];
    for (const p of m.params) {
      const t = p.type.replace(/\s+/g, ' ');
      if (/\*\s*\*$/.test(t)) {
        lines2.push('\t\tif (' + p.name + ') { *' + p.name + ' = NULL; }');
        touched.add(p.name);
        nulled.push(p.name);
      } else if (isGet && !/CONST|const/.test(t) && structOut.test(t)) {
        lines2.push('\t\tif (' + p.name + ') { memset(' + p.name + ', 0, sizeof(*' + p.name + ')); }');
        touched.add(p.name);
        zeroed.push(p.name);
      } else if (isGet && /^DWORD\s*\*$/.test(t) && !m.params.some((q) => /Count/.test(q.name))) {
        lines2.push('\t\tif (' + p.name + ') { *' + p.name + ' = 0; }');
        touched.add(p.name);
        zeroed.push(p.name);
      }
    }
    // Every parameter not touched above is still named in the body, so the strictest warnings stay quiet
    for (const p of m.params) {
      if (!touched.has(p.name)) {
        lines2.push('\t\t(void)' + p.name + ';');
      }
    }
    let ret;
    if (m.type === 'HRESULT' && m.name === 'QueryInterface') {
      ret = 'E_NOINTERFACE';
    } else if (m.type === 'void') {
      ret = null;
    } else if (Object.prototype.hasOwnProperty.call(kRefusal, m.type)) {
      ret = kRefusal[m.type];
    } else {
      throw new Error('a return type not handled: ' + m.type + ' ' + m.name);
    }
    if (ret !== null) {
      lines2.push('\t\treturn ' + ret + ';');
    }
    // The method's comment: its call number, what it clears, and what it gives back
    const does = [m.name + ': counted as call ' + i];
    if (nulled.length) {
      does.push('sets ' + nulled.join(', ') + ' to null');
    }
    if (zeroed.length) {
      does.push('zeroes ' + zeroed.join(', '));
    }
    does.push(ret === null ? 'gives back nothing' : 'gives back ' + ret);
    lines.push('\t// ' + does.join('; '));
    lines.push('\t' + decl);
    lines.push('\t{');
    lines.push(...lines2);
    lines.push('\t}');
    lines.push('');
  });
  lines.push('};');
}

const device = readInterface('DECLARE_INTERFACE_(IDirect3DDevice9, IUnknown)');
const texture = readInterface('DECLARE_INTERFACE_(IDirect3DTexture9, IDirect3DBaseTexture9)');

const lines = [];
lines.push('// render_tripwire_device.h: made by tools/gen-tripwire.js from the Windows SDK ' + version + '\'s d3d9.h (IDirect3DDevice9, ' + device.length
  + ' methods; IDirect3DTexture9, ' + texture.length + ').');
lines.push('// Not written by hand: run the tool again, never edit this. Stand-ins for the card that refuse everything and count each call, for the');
lines.push('// tests that need one (one_pixel_picture_test.cpp): its includer defines Tripwire_Note(int call, void *where) and');
lines.push('// Tripwire_NoteTexture(int call, void *where) before it.');
lines.push('');
writeClass(lines, 'TripwireDevice', 'IDirect3DDevice9', device, 'Tripwire_Note', 'TripwireCallNames', 'TRIPWIRE_CALLS');
lines.push('');
writeClass(lines, 'TripwireTexture', 'IDirect3DTexture9', texture, 'Tripwire_NoteTexture', 'TripwireTextureCallNames', 'TRIPWIRE_TEXTURE_CALLS');
fs.writeFileSync(out, lines.join('\n') + '\n');
console.log(device.length + ' device methods and ' + texture.length + ' texture methods written to ' + out);
