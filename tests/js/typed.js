// ArrayBuffer, typed arrays, DataView, TextEncoder/Decoder, Blob, Response bytes (v0.15). The .out file is Node's output.
function show(l, v) { console.log(l + ': ' + v); }
var b = new ArrayBuffer(16);
show('abuf', [b.byteLength, b instanceof ArrayBuffer, ArrayBuffer.isView(b), ArrayBuffer.isView(new Uint8Array(1))]);
var u8 = new Uint8Array(b), u32 = new Uint32Array(b, 4, 2), i16 = new Int16Array(b, 8);
show('lens', [u8.length, u32.length, i16.length, u32.byteOffset, i16.byteOffset, u32.byteLength, i16.byteLength, u8.buffer === b]);
u32[0] = 0x01020304; u32[1] = 0xFFFFFFFF;
show('shared', Array.from(u8).join(','));
show('i16', Array.from(i16).join(','));
u8[0] = 300; u8[1] = -1; u8[2] = 3.9; u8[3] = 'x'; show('wrap', [u8[0], u8[1], u8[2], u8[3]]);
var c = new Uint8ClampedArray(6); c[0] = 300; c[1] = -5; c[2] = 1.5; c[3] = 2.5; c[4] = 0.49; c[5] = NaN; show('clamp', Array.from(c).join(','));
var f = new Float32Array([1.1, 16777217, -0.5, 1e40, NaN]); show('f32', Array.from(f).join(','));
var d = new Float64Array(2); d[0] = Math.PI; d[1] = -1e-300; show('f64', Array.from(d).join(','));
var i8 = new Int8Array([127, 128, 255, -129, 1000]); show('i8', Array.from(i8).join(','));
var i32 = new Int32Array([2147483647, 2147483648, -2147483649, 4294967296 + 5]); show('i32', Array.from(i32).join(','));
var u16 = new Uint16Array([65535, 65536, -1]); show('u16', Array.from(u16).join(','));
u8[100] = 1; show('oob', [u8[100], u8.length, 5 in u8, 100 in u8]);
show('bpe', [Uint8Array.BYTES_PER_ELEMENT, Int16Array.BYTES_PER_ELEMENT, Float64Array.BYTES_PER_ELEMENT, new Float32Array(1).BYTES_PER_ELEMENT]);
var a = new Uint8Array([5, 1, 4, 2, 3]);
show('sub', Array.from(a.subarray(1, 4)).join(','));
var sub = a.subarray(2); sub[0] = 99; show('subshare', Array.from(a).join(','));
var sl = a.slice(1, 3); sl[0] = 0; show('slice', [Array.from(sl).join(','), Array.from(a).join(',')]);
show('neg', [Array.from(a.slice(-2)).join(','), Array.from(a.subarray(-3, -1)).join(',')]);
show('fill', Array.from(new Uint8Array(5).fill(7, 1, 3)).join(','));
var s = new Uint8Array(6); s.set([1, 2, 3], 2); s.set(new Uint8Array([9, 8]), 0); show('set', Array.from(s).join(','));
var big = new Uint16Array(4); big.set(new Uint8Array([1, 2, 3, 4])); show('setconv', Array.from(big).join(','));
var ov = new Uint8Array([1, 2, 3, 4, 5]); ov.set(ov.subarray(0, 3), 2); show('overlap', Array.from(ov).join(','));
try { s.set([1, 2, 3, 4, 5, 6, 7]); } catch (e) { show('setrange', e.name); }
show('map', Array.from(new Uint8Array([1, 2, 3]).map(function (x) { return x * 100; })).join(','));
show('filter', Array.from(new Int16Array([1, -2, 3, -4]).filter(function (x) { return x < 0; })).join(','));
show('reduce', new Uint8Array([1, 2, 3, 4]).reduce(function (p, x) { return p + x; }, 10));
show('join', [new Uint8Array([1, 2, 3]).join('-'), String(new Uint8Array([1, 2])), new Float32Array([0.5, 2]).join()]);
show('idx', [a.indexOf(99), a.includes(4), a.lastIndexOf(2), new Float32Array([NaN]).includes(NaN)]);
show('sort', [Array.from(new Int8Array([3, -1, 2, -5]).sort()).join(','), Array.from(new Uint8Array([3, 1, 2]).sort(function (x, y) { return y - x; })).join(',')]);
show('rev', Array.from(new Uint8Array([1, 2, 3]).reverse()).join(','));
show('iter', [...new Uint8Array([4, 5, 6])].join(','));
var o = []; for (var x of new Int8Array([7, 8])) o.push(x); show('forof', o.join(','));
show('from', [Array.from(Uint8Array.from([1, 2, 3], function (x) { return x * 2; })).join(','), Array.from(Float32Array.of(1.5, 2.5)).join(',')]);
show('every', [new Uint8Array([2, 4]).every(function (x) { return x % 2 === 0; }), new Uint8Array([1, 3]).some(function (x) { return x === 3; })]);
show('find', [new Uint8Array([5, 6, 7]).find(function (x) { return x > 5; }), new Uint8Array([5, 6, 7]).findIndex(function (x) { return x > 6; }), new Uint8Array([1, 2]).at(-1)]);
var ent = []; for (var e of new Uint8Array([9, 8]).entries()) ent.push(e.join(':')); show('entries', ent.join(','));
show('ctor', [new Uint8Array(3).constructor === Uint8Array, new Uint8Array(2) instanceof Uint8Array, Object.getPrototypeOf(Uint8Array) === Object.getPrototypeOf(Int8Array), new Float32Array([1, 2, 3]) instanceof Float32Array]);
show('copy', Array.from(new Uint8Array(new Uint16Array([258, 259]))).join(','));
show('arraylike', Array.from(new Uint8Array({ length: 3, 0: 7, 1: 8, 2: 9 })).join(','));
try { new Uint16Array(new ArrayBuffer(8), 1); } catch (e) { show('align', e.name); }
try { new Uint16Array(new ArrayBuffer(7)); } catch (e) { show('mult', e.name); }
try { Uint8Array(2); } catch (e) { show('nonew', e.name); }
try { new ArrayBuffer(-1); } catch (e) { show('neglen', e.name); }
var ab2 = new ArrayBuffer(8); new Uint8Array(ab2).set([1, 2, 3, 4, 5, 6, 7, 8]);
show('absl', [Array.from(new Uint8Array(ab2.slice(2, 5))).join(','), ab2.slice(-3).byteLength]);
// DataView
var dv = new DataView(new ArrayBuffer(16), 2, 12);
show('dvprops', [dv.byteLength, dv.byteOffset, dv.buffer.byteLength]);
dv.setUint32(0, 0x01020304); dv.setUint32(4, 0x01020304, true); show('dvend', Array.from(new Uint8Array(dv.buffer, 2, 8)).join(','));
dv.setInt16(8, -2); dv.setFloat32(0, 1.5); dv.setFloat64(4, -2.25, true);
show('dvget', [dv.getInt16(8), dv.getUint16(8), dv.getUint16(8, true), dv.getFloat32(0), dv.getFloat64(4, true), dv.getInt8(0), dv.getUint8(0)]);
dv.setInt8(11, -1); dv.setUint8(10, 200); show('dv8', [dv.getInt8(11), dv.getUint8(11), dv.getInt8(10)]);
try { dv.getUint32(10); } catch (e) { show('dvrange', e.name); }
// text and bytes
var enc = new TextEncoder().encode('héllo €😀'); show('enc', Array.from(enc).join(','));
show('dec', new TextDecoder().decode(enc) + '|' + new TextDecoder().decode(enc.buffer) + '|' + new TextDecoder().decode(new DataView(enc.buffer, 1, 2)));
show('dec2', new TextDecoder().decode(new Uint8Array([0x41, 0x42, 0x43]).subarray(1)));
var bl = new Blob(['ab', new Uint8Array([99, 100]), new Blob(['é'])], { type: 'text/x-t' });
show('blob', [bl.size, bl.type]);
Promise.all([bl.text(), bl.arrayBuffer(), bl.slice(1, 4).text(), new Response(new Uint8Array([104, 105])).text(), new Response('héé').arrayBuffer(), new Response(new Uint8Array([0, 255, 128]).buffer).arrayBuffer()]).then(function (r) {
  show('blobtext', r[0]); show('blobbuf', Array.from(new Uint8Array(r[1])).join(','));
  show('blobslice', r[2]); show('resptext', r[3]); show('respbuf', Array.from(new Uint8Array(r[4])).join(','));
  show('binary', Array.from(new Uint8Array(r[5])).join(','));
  console.log(new Uint8Array([1, 2, 3]));
  console.log(new Float32Array(0));
});
