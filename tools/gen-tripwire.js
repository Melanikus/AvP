// gen-tripwire.js: makes 3dc/render_tripwire_device.h, a stand-in device's methods (a card that refuses everything), from the Windows SDK's own
// IDirect3DDevice9 declaration in d3d9.h, so none is missed and none is made up. Written 2026-12-03 for the AvP port.
//
//   node tools/gen-tripwire.js 10.0.26100.0        (the Windows SDK's version: the one under Windows Kits\10\Include)
//
// Each method: counted (Tripwire_Note: which method, and its caller's return address), every interface out-pointer set to null, a Get
// method's struct or single DWORD out-parameter zeroed, and a failure returned (D3DERR_INVALIDCALL), so code that checks never reads
// garbage. A parameter the SDK leaves unnamed gets a name (unnamed<n>), so the body can mark it used.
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
const out = path.join(__dirname, '..', '3dc', 'render_tripwire_device.h');
const h = fs.readFileSync(header, 'utf8').replace(/\r/g, '');
const start = h.indexOf('DECLARE_INTERFACE_(IDirect3DDevice9, IUnknown)');
const end = h.indexOf('\n};', start);
if (start < 0 || end < 0) {
  throw new Error('IDirect3DDevice9 not found');
}
const body = h.slice(start, end);

// One method a declaration: STDMETHOD(Name)(THIS_ params) PURE; or STDMETHOD_(Type,Name)(THIS) PURE;, possibly over several lines
const decls = body.replace(/\s+/g, ' ').match(/STDMETHOD_?\([^)]*\)\s*\([^;]*\)\s*PURE;/g);
const methods = decls.map((d) => {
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

const structOut = /^(D3D[A-Z0-9_]+|RECT|PALETTEENTRY)\s*\*$/;
const lines = [];
lines.push('// render_tripwire_device.h: made by tools/gen-tripwire.js from the Windows SDK ' + version + '\'s d3d9.h (IDirect3DDevice9, ' + methods.length
  + ' methods).');
lines.push('// Not written by hand: run the tool again, never edit this. A stand-in for the card that refuses everything and counts each call,');
lines.push('// for the tests that need one (one_pixel_picture_test.cpp): its includer defines Tripwire_Note(int call, void *where) before it.');
lines.push('');
lines.push('#define TRIPWIRE_CALLS ' + methods.length);
lines.push('');
lines.push('static const char *const TripwireCallNames[TRIPWIRE_CALLS] =');
lines.push('{');
methods.forEach((m, i) => lines.push('\t"' + m.name + '"' + (i < methods.length - 1 ? ',' : '')));
lines.push('};');
lines.push('');
lines.push('class TripwireDevice : public IDirect3DDevice9');
lines.push('{');
lines.push('public:');

methods.forEach((m, i) => {
  const sig = m.params.map((p) => p.type + ' ' + p.name).join(', ');
  const decl = m.type === 'HRESULT' ? 'STDMETHOD(' + m.name + ')(' + sig + ')' : 'STDMETHOD_(' + m.type + ', ' + m.name + ')(' + sig + ')';
  const lines2 = ['\t\tTripwire_Note(' + i + ', _ReturnAddress());'];
  const isGet = /^Get/.test(m.name);
  const touched = new Set();
  for (const p of m.params) {
    const t = p.type.replace(/\s+/g, ' ');
    if (/\*\s*\*$/.test(t)) {
      lines2.push('\t\tif (' + p.name + ') { *' + p.name + ' = NULL; }');
      touched.add(p.name);
    } else if (isGet && !/CONST|const/.test(t) && structOut.test(t)) {
      lines2.push('\t\tif (' + p.name + ') { memset(' + p.name + ', 0, sizeof(*' + p.name + ')); }');
      touched.add(p.name);
    } else if (isGet && /^DWORD\s*\*$/.test(t) && !m.params.some((q) => /Count/.test(q.name))) {
      lines2.push('\t\tif (' + p.name + ') { *' + p.name + ' = 0; }');
      touched.add(p.name);
    }
  }
  // Every parameter not touched above is still named in the body, so the strictest warnings stay quiet
  for (const p of m.params) {
    if (!touched.has(p.name)) {
      lines2.push('\t\t(void)' + p.name + ';');
    }
  }
  let ret;
  if (m.type === 'HRESULT') {
    ret = m.name === 'QueryInterface' ? 'E_NOINTERFACE' : 'D3DERR_INVALIDCALL';
  } else if (m.type === 'ULONG') {
    ret = '1';
  } else if (m.type === 'UINT') {
    ret = '0';
  } else if (m.type === 'BOOL') {
    ret = 'FALSE';
  } else if (m.type === 'float') {
    ret = '0.0f';
  } else if (m.type === 'void') {
    ret = null;
  } else {
    throw new Error('a return type not handled: ' + m.type + ' ' + m.name);
  }
  if (ret !== null) {
    lines2.push('\t\treturn ' + ret + ';');
  }
  lines.push('\t' + decl);
  lines.push('\t{');
  lines.push(...lines2);
  lines.push('\t}');
  lines.push('');
});
lines.push('};');
fs.writeFileSync(out, lines.join('\n') + '\n');
console.log(methods.length + ' methods written to ' + out);
