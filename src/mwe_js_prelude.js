/* SPDX-License-Identifier: GPL-3.0-only */
/* MiniWebEngine v0.9 JavaScript prelude: web platform APIs implemented in JavaScript.
 * tools/gen_prelude.py turns this file into src/mwe_js_prelude.h (a C string); it runs once before the page's
 * scripts. Limits are listed in README.md ("JavaScript"). Only features the engine supports are used here. */
(function (g) {
  'use strict';
  function def(o, n, f) { Object.defineProperty(o, n, { value: f, writable: true, configurable: true, enumerable: false }); }
  function missing(o, n, f) { if (typeof o[n] === 'undefined') def(o, n, f); }

  /* ---- Object / Array / String / Number additions ---- */
  missing(Object, 'fromEntries', function (it) { var o = {}; for (var e of it) o[e[0]] = e[1]; return o; });
  missing(Object, 'hasOwn', function (o, k) { return Object.prototype.hasOwnProperty.call(o, k); });
  missing(Object, 'groupBy', function (it, f) { var o = {}, i = 0; for (var x of it) { var k = f(x, i++); (o[k] = o[k] || []).push(x); } return o; });
  var AP = Array.prototype;
  missing(AP, 'flatMap', function (f, t) { var r = []; for (var i = 0; i < this.length; i++) { var v = f.call(t, this[i], i, this); if (Array.isArray(v)) { for (var j = 0; j < v.length; j++) r.push(v[j]); } else r.push(v); } return r; });
  missing(AP, 'findLast', function (f, t) { for (var i = this.length - 1; i >= 0; i--) if (f.call(t, this[i], i, this)) return this[i]; return undefined; });
  missing(AP, 'findLastIndex', function (f, t) { for (var i = this.length - 1; i >= 0; i--) if (f.call(t, this[i], i, this)) return i; return -1; });
  missing(AP, 'toSorted', function (f) { return this.slice().sort(f); });
  missing(AP, 'toReversed', function () { return this.slice().reverse(); });
  missing(AP, 'toSpliced', function () { var a = this.slice(); a.splice.apply(a, arguments); return a; });
  missing(AP, 'with', function (i, v) { var a = this.slice(); if (i < 0) i += a.length; if (i < 0 || i >= a.length) throw new RangeError('Invalid index'); a[i] = v; return a; });
  missing(String, 'fromCodePoint', function () {
    var s = '';
    for (var i = 0; i < arguments.length; i++) {
      var c = arguments[i];
      if (c > 0xFFFF) { c -= 0x10000; s += String.fromCharCode(0xD800 + (c >> 10), 0xDC00 + (c & 1023)); } else s += String.fromCharCode(c);
    }
    return s;
  });
  missing(String, 'raw', function (s) { var r = s.raw || s, o = ''; for (var i = 0; i < r.length; i++) { o += r[i]; if (i + 1 < r.length && i + 1 < arguments.length) o += arguments[i + 1]; } return o; });
  missing(String.prototype, 'normalize', function () { return String(this); });
  missing(String.prototype, 'isWellFormed', function () { return true; });
  function group(s, sep) { var neg = s[0] === '-'; if (neg) s = s.slice(1); var o = ''; while (s.length > 3) { o = sep + s.slice(-3) + o; s = s.slice(0, -3); } return (neg ? '-' : '') + s + o; }
  function fmtNum(n, opt) {
    opt = opt || {};
    if (n !== n) return 'NaN';
    var style = opt.style || 'decimal', minF = opt.minimumFractionDigits, maxF = opt.maximumFractionDigits;
    if (style === 'percent') n = n * 100;
    if (minF === undefined) minF = style === 'currency' ? 2 : 0;
    if (maxF === undefined) maxF = Math.max(minF, style === 'currency' ? 2 : style === 'percent' ? 0 : 3);
    var neg = n < 0; if (neg) n = -n;
    var f = n.toFixed(maxF), p = f.split('.'), ip = p[0], fp = p[1] || '';
    while (fp.length > minF && fp[fp.length - 1] === '0') fp = fp.slice(0, -1);
    var s = (opt.useGrouping === false ? ip : group(ip, ',')) + (fp ? '.' + fp : '');
    if (style === 'currency') s = ({ USD: '$', EUR: '\u20ac', GBP: '\u00a3', JPY: '\u00a5', KRW: '\u20a9' }[opt.currency] || (opt.currency + '\u00a0')) + s;
    if (style === 'percent') s += '%';
    return (neg ? '-' : '') + s;
  }
  def(Number.prototype, 'toLocaleString', function (loc, opt) { return fmtNum(Number(this), opt); });
  var pad2 = function (n) { return (n < 10 ? '0' : '') + n; };
  var MONTHS = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November', 'December'];
  var DAYS = ['Sunday', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday'];
  function fmtDate(d, opt, which) {
    opt = opt || {};
    var o = '', hasDate = opt.year || opt.month || opt.day || opt.weekday, hasTime = opt.hour || opt.minute || opt.second;
    if (opt.dateStyle || opt.timeStyle) { hasDate = !!opt.dateStyle; hasTime = !!opt.timeStyle; }
    if (!hasDate && !hasTime) { hasDate = which !== 'time'; hasTime = which !== 'date'; opt = {}; }
    if (hasDate) {
      if (opt.month === 'long' || opt.month === 'short' || opt.dateStyle === 'long' || opt.dateStyle === 'medium') {
        var m = MONTHS[d.getMonth()]; if (opt.month === 'short' || opt.dateStyle === 'medium') m = m.slice(0, 3);
        o = (opt.weekday ? DAYS[d.getDay()].slice(0, opt.weekday === 'long' ? 99 : 3) + ', ' : '') + m + ' ' + d.getDate() + ', ' + d.getFullYear();
      } else o = (d.getMonth() + 1) + '/' + d.getDate() + '/' + d.getFullYear();
    }
    if (hasTime) {
      var h = d.getHours(), ap = h >= 12 ? 'PM' : 'AM'; h = h % 12 || 12;
      o += (o ? ', ' : '') + h + ':' + pad2(d.getMinutes()) + (opt.second || opt.timeStyle === 'medium' ? ':' + pad2(d.getSeconds()) : '') + ' ' + ap;
    }
    return o;
  }
  def(Date.prototype, 'toLocaleDateString', function (l, o) { return fmtDate(this, o, 'date'); });
  def(Date.prototype, 'toLocaleTimeString', function (l, o) { return fmtDate(this, o, 'time'); });
  def(Date.prototype, 'toLocaleString', function (l, o) { return fmtDate(this, o); });
  if (typeof g.Intl === 'undefined') {
    g.Intl = {
      NumberFormat: function (l, o) { if (!(this instanceof g.Intl.NumberFormat)) return new g.Intl.NumberFormat(l, o); this.format = function (n) { return fmtNum(Number(n), o); }; this.resolvedOptions = function () { return { locale: 'en-US' }; }; },
      DateTimeFormat: function (l, o) { if (!(this instanceof g.Intl.DateTimeFormat)) return new g.Intl.DateTimeFormat(l, o); this.format = function (d) { return fmtDate(new Date(d), o); }; this.resolvedOptions = function () { return { locale: 'en-US', timeZone: 'UTC' }; }; },
      PluralRules: function () { this.select = function (n) { return n === 1 ? 'one' : 'other'; }; },
      Collator: function () { this.compare = function (a, b) { return a < b ? -1 : a > b ? 1 : 0; }; },
      ListFormat: function (l, o) { this.format = function (a) { a = Array.from(a); var w = o && o.type === 'disjunction' ? 'or' : 'and'; return a.length < 3 ? a.join(' ' + w + ' ') : a.slice(0, -1).join(', ') + ', ' + w + ' ' + a[a.length - 1]; }; },
      RelativeTimeFormat: function () { this.format = function (v, u) { var a = Math.abs(v); return v < 0 ? a + ' ' + u + (a === 1 ? '' : 's') + ' ago' : 'in ' + a + ' ' + u + (a === 1 ? '' : 's'); }; }
    };
  }



  missing(Object, 'getOwnPropertyNames', function (o) { return Object.keys(o); });
  /* <template>.content: a fragment holding clones of the template's children (the parser keeps them as children) */
  if (g.document && g.document.createElement) {
    try {
      var EP = Object.getPrototypeOf(g.document.createElement('div'));
      if (EP && typeof EP.content === 'undefined') Object.defineProperty(EP, 'content', { configurable: true, enumerable: false, get: function () {
        if (String(this.tagName).toUpperCase() !== 'TEMPLATE') return undefined;
        var f = g.document.createDocumentFragment(), n = this.childNodes;
        for (var i = 0; i < n.length; i++) f.appendChild(n[i].cloneNode(true));
        return f;
      } });
    } catch (e) {}
  }

  /* ---- Reflect, getOwnPropertyDescriptors ---- */
  missing(Object, 'getOwnPropertyDescriptors', function (o) { var r = {}; for (var k of Object.getOwnPropertyNames(o)) r[k] = Object.getOwnPropertyDescriptor(o, k); return r; });
  if (typeof g.Reflect === 'undefined') g.Reflect = {
    ownKeys: function (o) { return Object.getOwnPropertyNames(o); }, has: function (o, k) { return k in o; },
    get: function (o, k) { return o[k]; }, set: function (o, k, v) { o[k] = v; return true; },
    getPrototypeOf: function (o) { return Object.getPrototypeOf(o); }, setPrototypeOf: function (o, p) { Object.setPrototypeOf(o, p); return true; },
    defineProperty: function (o, k, d) { try { Object.defineProperty(o, k, d); return true; } catch (e) { return false; } },
    deleteProperty: function (o, k) { return delete o[k]; }, getOwnPropertyDescriptor: function (o, k) { return Object.getOwnPropertyDescriptor(o, k); },
    apply: function (f, t, a) { return f.apply(t, a); }, construct: function (C, a) { return new (Function.prototype.bind.apply(C, [null].concat(Array.from(a))))(); },
    isExtensible: function (o) { return Object.isExtensible(o); }, preventExtensions: function (o) { Object.preventExtensions(o); return true; }
  };

  /* ---- Errors ---- */
  var anyNative = Promise.any;
  Promise.any = function (it) { return anyNative.call(Promise, it).catch(function (e) { if (e && e.errors !== undefined && !(e instanceof g.AggregateError)) throw new g.AggregateError(e.errors, e.message); throw e; }); };
  g.AggregateError = class AggregateError extends Error { constructor(errors, msg) { super(msg); this.name = 'AggregateError'; this.errors = Array.from(errors || []); } };

  /* ---- base64, text encoding, typed arrays (array-backed: values are not wrapped to the element width) ---- */
  var B64 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';
  g.btoa = function (s) {
    s = String(s); var o = '';
    for (var i = 0; i < s.length; i += 3) {
      var a = s.charCodeAt(i), b = s.charCodeAt(i + 1), c = s.charCodeAt(i + 2);
      if (a > 255 || b > 255 || c > 255) throw new Error('Invalid character');
      o += B64[a >> 2] + B64[((a & 3) << 4) | ((b || 0) >> 4)] + (i + 1 < s.length ? B64[((b & 15) << 2) | ((c || 0) >> 6)] : '=') + (i + 2 < s.length ? B64[c & 63] : '=');
    }
    return o;
  };
  g.atob = function (s) {
    s = String(s).replace(/[\s=]+/g, ''); var o = '', acc = 0, nb = 0;
    for (var i = 0; i < s.length; i++) {
      var v = B64.indexOf(s[i]); if (v < 0) throw new Error('The string to be decoded is not correctly encoded.');
      acc = (acc << 6) | v; nb += 6;
      if (nb >= 8) { nb -= 8; o += String.fromCharCode((acc >> nb) & 255); }
    }
    return o;
  };
  /* ---- typed arrays (v0.15: the storage is native, see mwe_js_typed.h; these are the methods that only need indexing) ---- */
  var TA = Object.getPrototypeOf(g.Uint8Array), TP = TA.prototype;
  function kind(t) { return t.constructor; }
  def(TP, 'forEach', function (f, t) { for (var i = 0; i < this.length; i++) f.call(t, this[i], i, this); });
  def(TP, 'map', function (f, t) { var r = new (kind(this))(this.length); for (var i = 0; i < this.length; i++) r[i] = f.call(t, this[i], i, this); return r; });
  def(TP, 'filter', function (f, t) { var a = []; for (var i = 0; i < this.length; i++) if (f.call(t, this[i], i, this)) a.push(this[i]); return new (kind(this))(a); });
  def(TP, 'reduce', function (f, init) { var i = 0, acc = init; if (arguments.length < 2) { if (!this.length) throw new TypeError('Reduce of empty array with no initial value'); acc = this[i++]; } for (; i < this.length; i++) acc = f(acc, this[i], i, this); return acc; });
  def(TP, 'reduceRight', function (f, init) { var i = this.length - 1, acc = init; if (arguments.length < 2) { if (!this.length) throw new TypeError('Reduce of empty array with no initial value'); acc = this[i--]; } for (; i >= 0; i--) acc = f(acc, this[i], i, this); return acc; });
  def(TP, 'join', function (sep) { sep = sep === undefined ? ',' : String(sep); var s = ''; for (var i = 0; i < this.length; i++) s += (i ? sep : '') + this[i]; return s; });
  def(TP, 'toString', function () { return this.join(','); });
  def(TP, 'indexOf', function (v, from) { for (var i = from < 0 ? Math.max(0, this.length + from) : from || 0; i < this.length; i++) if (this[i] === v) return i; return -1; });
  def(TP, 'lastIndexOf', function (v, from) { for (var i = from === undefined ? this.length - 1 : from < 0 ? this.length + from : Math.min(from, this.length - 1); i >= 0; i--) if (this[i] === v) return i; return -1; });
  def(TP, 'includes', function (v, from) { for (var i = from < 0 ? Math.max(0, this.length + from) : from || 0; i < this.length; i++) if (this[i] === v || (v !== v && this[i] !== this[i])) return true; return false; });
  def(TP, 'every', function (f, t) { for (var i = 0; i < this.length; i++) if (!f.call(t, this[i], i, this)) return false; return true; });
  def(TP, 'some', function (f, t) { for (var i = 0; i < this.length; i++) if (f.call(t, this[i], i, this)) return true; return false; });
  def(TP, 'find', function (f, t) { for (var i = 0; i < this.length; i++) if (f.call(t, this[i], i, this)) return this[i]; });
  def(TP, 'findIndex', function (f, t) { for (var i = 0; i < this.length; i++) if (f.call(t, this[i], i, this)) return i; return -1; });
  def(TP, 'findLast', function (f, t) { for (var i = this.length - 1; i >= 0; i--) if (f.call(t, this[i], i, this)) return this[i]; });
  def(TP, 'findLastIndex', function (f, t) { for (var i = this.length - 1; i >= 0; i--) if (f.call(t, this[i], i, this)) return i; return -1; });
  def(TP, 'at', function (i) { i = Math.trunc(i) || 0; if (i < 0) i += this.length; return this[i]; });
  def(TP, 'reverse', function () { for (var i = 0, j = this.length - 1; i < j; i++, j--) { var t = this[i]; this[i] = this[j]; this[j] = t; } return this; });
  def(TP, 'sort', function (cmp) { var a = Array.prototype.slice.call(this.length ? Array.from(this) : []); a.sort(cmp || function (x, y) { return x < y ? -1 : x > y ? 1 : x === y ? 0 : x !== x ? (y !== y ? 0 : 1) : -1; }); for (var i = 0; i < a.length; i++) this[i] = a[i]; return this; });
  def(TP, 'copyWithin', function (target, start, end) { var a = Array.from(this), len = a.length; target = target < 0 ? Math.max(0, len + target) : Math.min(target, len); start = start === undefined ? 0 : start < 0 ? Math.max(0, len + start) : Math.min(start, len); end = end === undefined ? len : end < 0 ? Math.max(0, len + end) : Math.min(end, len); for (var i = start; i < end && target < len; i++) this[target++] = a[i]; return this; });
  def(TP, 'toReversed', function () { return new (kind(this))(this).reverse(); });
  def(TP, 'toSorted', function (cmp) { return new (kind(this))(this).sort(cmp); });
  def(TP, 'with', function (i, v) { var r = new (kind(this))(this); if (i < 0) i += this.length; if (i < 0 || i >= this.length) throw new RangeError('Invalid typed array index'); r[i] = v; return r; });
  def(TP, 'keys', function () { var i = 0, t = this; return { next: function () { return i < t.length ? { value: i++, done: false } : { value: undefined, done: true }; }, [Symbol.iterator]() { return this; } }; });
  def(TP, 'values', function () { var i = 0, t = this; return { next: function () { return i < t.length ? { value: t[i++], done: false } : { value: undefined, done: true }; }, [Symbol.iterator]() { return this; } }; });
  def(TP, 'entries', function () { var i = 0, t = this; return { next: function () { return i < t.length ? { value: [i, t[i++]], done: false } : { value: undefined, done: true }; }, [Symbol.iterator]() { return this; } }; });
  TP[Symbol.iterator] = TP.values;
  TA.from = function (src, f, t) { return new this(Array.from(src, f, t)); };
  TA.of = function () { return new this(Array.from(arguments)); };
  /* ---- ES modules (v0.15): URL resolution, cache, graph loading, linking, evaluation order, namespaces, import(), import maps ----
   * Natives: __modCompile / __modAlias / __modGet / __modRun / __modEnv / __modDecl (mwe_js_module.h). A module body runs as an async
   * function in its own environment, so top-level await works; imported bindings are live aliases of the exporting module's variables. */
  var modCache = {}, modCount = 0, importMap = { imports: {}, scopes: {} };
  function docBase() { return (g.location && g.location.href) || 'about:blank'; }
  function mapLookup(table, spec) {
    var best = null, k;
    for (k in table) {
      if (k === spec) return table[k];
      if (k.charAt(k.length - 1) === '/' && spec.indexOf(k) === 0 && (best === null || k.length > best.length)) best = k;
    }
    return best === null ? null : (table[best] === null ? null : table[best] + spec.slice(best.length));
  }
  function resolveSpec(spec, base) {
    var m = null, k, scope = null;
    for (k in importMap.scopes) if (base.indexOf(k) === 0 && (scope === null || k.length > scope.length)) scope = k;
    if (scope !== null) m = mapLookup(importMap.scopes[scope], spec);
    if (m === null) m = mapLookup(importMap.imports, spec);
    if (m !== null) spec = new URL(m, docBase()).href;
    if (/^[a-zA-Z][a-zA-Z0-9+.\-]*:/.test(spec)) return new URL(spec).href;
    if (spec.charAt(0) === '/' || spec.indexOf('./') === 0 || spec.indexOf('../') === 0) return new URL(spec, base).href;
    throw new TypeError("Failed to resolve module specifier '" + spec + "'. Relative references must start with either \"/\", \"./\", or \"../\".");
  }
  function fetchSource(url) {
    if (url.indexOf('data:') === 0) {
      var c = url.indexOf(','), head = url.slice(5, c), body = url.slice(c + 1);
      return Promise.resolve(/;base64$/.test(head) ? g.atob(body) : decodeURIComponent(body));
    }
    return fetch(url).then(function (r) { if (!r.ok) throw new TypeError("Failed to fetch dynamically imported module: " + url + " (status " + r.status + ")"); return r.text(); });
  }
  function ckey(url, json) { return json ? url + '|json' : url; }
  function entryFromText(url, text, json) {
    var e = { url: url, key: ckey(url, json), json: json, deps: [], ns: null, evalp: null };
    modCache[e.key] = e;
    try {
      if (json) { e.env = g.__modEnv(); g.__modDecl(e.env, '*default*', JSON.parse(text)); e.R = null; }
      else {
        e.R = g.__modCompile(url, text); e.env = e.R.env;
        e.R.requests.forEach(function (spec) { e.deps.push({ spec: spec, url: resolveSpec(spec, url), json: e.R.attrs[spec] === 'json' }); });
      }
    } catch (err) { delete modCache[e.key]; throw err; }
    e.fetched = Promise.resolve(e);
    e.deps.forEach(function (d) { ensure(d.url, d.json); });
    return e;
  }
  function ensure(url, json) {
    var k = ckey(url, json), e = modCache[k];
    if (e) return e;
    e = modCache[k] = { url: url, key: k, json: json, deps: [], ns: null, evalp: null };
    e.fetched = fetchSource(url).then(function (text) {
      if (json) { e.env = g.__modEnv(); g.__modDecl(e.env, '*default*', JSON.parse(text)); e.R = null; return e; }
      e.R = g.__modCompile(url, text); e.env = e.R.env;
      e.R.requests.forEach(function (spec) { e.deps.push({ spec: spec, url: resolveSpec(spec, url), json: e.R.attrs[spec] === 'json' }); });
      e.deps.forEach(function (d) { ensure(d.url, d.json); });
      return e;
    });
    e.fetched.catch(function () { delete modCache[k]; });
    return e;
  }
  function depEntry(e, spec) { for (var i = 0; i < e.deps.length; i++) if (e.deps[i].spec === spec) return modCache[ckey(e.deps[i].url, e.deps[i].json)]; throw new Error('module request not loaded: ' + spec); }
  function loadGraph(e, seen) {
    if (seen[e.key]) return Promise.resolve();
    seen[e.key] = 1;
    return e.fetched.then(function () { return Promise.all(e.deps.map(function (d) { return loadGraph(ensure(d.url, d.json), seen); })); });
  }
  function resolveExport(e, name, visiting) {
    var R = e.R, i, vk = e.key + '\0' + name;
    visiting = visiting || {};
    if (visiting[vk]) return null;
    visiting[vk] = 1;
    if (!R) return name === 'default' ? { env: e.env, local: '*default*' } : null;
    for (i = 0; i < R.exports.length; i++) if (R.exports[i].name === name) return { env: e.env, local: R.exports[i].local };
    for (i = 0; i < R.reexports.length; i++) if (R.reexports[i].name === name) return resolveExport(depEntry(e, R.reexports[i].spec), R.reexports[i].imported, visiting);
    for (i = 0; i < R.nsexports.length; i++) if (R.nsexports[i].name === name) {
      var ln = '*ns:' + name + '*';
      g.__modDecl(e.env, ln, namespace(depEntry(e, R.nsexports[i].spec)));
      return { env: e.env, local: ln };
    }
    if (name !== 'default') for (i = 0; i < R.stars.length; i++) { var b = resolveExport(depEntry(e, R.stars[i]), name, visiting); if (b) return b; }
    return null;
  }
  function exportNames(e, out, seen) {
    var R = e.R, i;
    out = out || []; seen = seen || {};
    if (seen[e.key]) return out;
    seen[e.key] = 1;
    if (!R) { out.push('default'); return out; }
    R.exports.forEach(function (x) { out.push(x.name); });
    R.reexports.forEach(function (x) { out.push(x.name); });
    R.nsexports.forEach(function (x) { out.push(x.name); });
    R.stars.forEach(function (s) { exportNames(depEntry(e, s), out, seen).forEach(function () { }); });
    return out;
  }
  function namespace(e) {
    if (e.ns) return e.ns;
    var ns = Object.create(null), names = exportNames(e).filter(function (n, i, a) { return a.indexOf(n) === i; });
    e.ns = ns;
    if (e.R) { var seenStar = {}; names = names.filter(function (n) { return n !== 'default' || e.R.exports.some(function (x) { return x.name === 'default'; }) || e.R.reexports.some(function (x) { return x.name === 'default'; }); }); }
    names.sort();
    names.forEach(function (n) {
      var b = resolveExport(e, n);
      if (b) Object.defineProperty(ns, n, { enumerable: true, get: function () { return g.__modGet(b.env, b.local); } });
    });
    return ns;
  }
  function link(e, seen) {
    if (seen[e.key]) return;
    seen[e.key] = 1;
    e.deps.forEach(function (d) { link(modCache[ckey(d.url, d.json)], seen); });
    if (!e.R) return;
    e.R.imports.forEach(function (im) {
      var t = depEntry(e, im.spec);
      if (im.imported === '*') { g.__modDecl(e.env, im.local, namespace(t)); return; }
      var b = resolveExport(t, im.imported);
      if (!b) throw new SyntaxError("The requested module '" + im.spec + "' does not provide an export named '" + im.imported + "'");
      g.__modAlias(e.env, im.local, b.env, b.local);
    });
  }
  function evaluate(e, stack) {
    if (e.evalp) return e.evalp;
    stack = (stack || []).concat([e]);
    e.evalp = e.deps.reduce(function (p, d) {
      var de = modCache[ckey(d.url, d.json)];
      return p.then(function () { return stack.indexOf(de) >= 0 ? undefined : evaluate(de, stack); });
    }, Promise.resolve()).then(function () { return e.R ? g.__modRun(e.R) : undefined; });
    return e.evalp;
  }
  function instantiate(e) { return loadGraph(e, {}).then(function () { link(e, {}); return evaluate(e); }).then(function () { return namespace(e); }); }
  g.__dynimport = function (spec, referrer, options) {
    try {
      var at = options && (options.with || options.assert), json = !!(at && at.type === 'json');
      return instantiate(ensure(resolveSpec(String(spec), referrer || docBase()), json));
    } catch (err) { return Promise.reject(err); }
  };
  function uncaught(err) { setTimeout(function () { throw err; }, 0); }
  /* <script type="module"> (text = the script; url = its src, or '' for an inline script) and <script type="importmap"> */
  g.__runModule = function (text, src) {
    var url;
    try {
      url = src ? new URL(src, docBase()).href : docBase().split('#')[0] + '#module-' + (++modCount);
      var e = modCache[ckey(url, false)] || entryFromText(url, text, false);
      instantiate(e).catch(uncaught);
    } catch (err) { uncaught(err); }
  };
  g.__importMap = function (text) {
    try {
      var m = JSON.parse(text), k;
      for (k in (m.imports || {})) importMap.imports[k] = m.imports[k];
      for (k in (m.scopes || {})) { var sk = new URL(k, docBase()).href; importMap.scopes[sk] = importMap.scopes[sk] || {}; for (var j in m.scopes[k]) importMap.scopes[sk][j] = m.scopes[k][j]; }
    } catch (err) { uncaught(err); }
  };

  g.TextEncoder = class TextEncoder {
    get encoding() { return 'utf-8'; }
    encode(s) {
      s = String(s === undefined ? '' : s); var o = [];
      for (var i = 0; i < s.length; i++) {
        var c = s.charCodeAt(i);
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < s.length) { c = 0x10000 + ((c - 0xD800) << 10) + (s.charCodeAt(++i) - 0xDC00); }
        if (c < 0x80) o.push(c); else if (c < 0x800) o.push(0xC0 | (c >> 6), 0x80 | (c & 63));
        else if (c < 0x10000) o.push(0xE0 | (c >> 12), 0x80 | ((c >> 6) & 63), 0x80 | (c & 63));
        else o.push(0xF0 | (c >> 18), 0x80 | ((c >> 12) & 63), 0x80 | ((c >> 6) & 63), 0x80 | (c & 63));
      }
      return new g.Uint8Array(o);
    }
  };
  g.TextDecoder = class TextDecoder {
    constructor(label) { this.encoding = label || 'utf-8'; }
    decode(b) {
      if (!b) return '';
      if (b instanceof g.ArrayBuffer) b = new g.Uint8Array(b); else if (g.ArrayBuffer.isView(b) && !(b instanceof g.Uint8Array)) b = new g.Uint8Array(b.buffer, b.byteOffset, b.byteLength);
      var s = '', i = 0;
      while (i < b.length) {
        var c = b[i++], n = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
        if (n) c = c & (0x3F >> n);
        while (n-- > 0 && i < b.length) c = (c << 6) | (b[i++] & 63);
        s += String.fromCharCode(c);
      }
      return s;
    }
  };

  /* ---- structuredClone ---- */
  g.structuredClone = function (v) {
    var seen = new Map();
    function cl(x) {
      if (x === null || typeof x !== 'object') { if (typeof x === 'function') throw new Error('DataCloneError: function could not be cloned'); return x; }
      if (seen.has(x)) return seen.get(x);
      var r;
      if (Array.isArray(x)) { r = []; seen.set(x, r); for (var i = 0; i < x.length; i++) r[i] = cl(x[i]); return r; }
      if (x instanceof g.ArrayBuffer) return x.slice(0);
      if (g.ArrayBuffer.isView(x) && x.constructor !== g.DataView) return new x.constructor(x);
      if (x instanceof Date) return new Date(x.getTime());
      if (x instanceof Map) { r = new Map(); seen.set(x, r); x.forEach(function (val, k) { r.set(cl(k), cl(val)); }); return r; }
      if (x instanceof Set) { r = new Set(); seen.set(x, r); x.forEach(function (val) { r.add(cl(val)); }); return r; }
      r = {}; seen.set(x, r);
      for (var k of Object.keys(x)) r[k] = cl(x[k]);
      return r;
    }
    return cl(v);
  };

  /* ---- URLSearchParams / URL ---- */
  var enc = function (s) { return encodeURIComponent(s).replace(/%20/g, '+').replace(/[!'()~]/g, function (c) { return '%' + c.charCodeAt(0).toString(16).toUpperCase(); }); };
  var dec = function (s) { try { return decodeURIComponent(s.replace(/\+/g, ' ')); } catch (e) { return s; } };
  class URLSearchParams {
    constructor(init) {
      this._l = []; this._u = null;
      if (init && typeof init === 'object') {
        if (init instanceof URLSearchParams) this._l = init._l.map(function (p) { return [p[0], p[1]]; });
        else if (typeof init[Symbol.iterator] === 'function') { for (var p of init) this._l.push([String(p[0]), String(p[1])]); }
        else for (var k of Object.keys(init)) this._l.push([k, String(init[k])]);
      } else if (init) {
        init = String(init); if (init[0] === '?') init = init.slice(1);
        if (init) for (var part of init.split('&')) { if (!part) continue; var i = part.indexOf('='); this._l.push(i < 0 ? [dec(part), ''] : [dec(part.slice(0, i)), dec(part.slice(i + 1))]); }
      }
    }
    _sync() { if (this._u) this._u._setSearch(this.toString()); }
    get size() { return this._l.length; }
    append(k, v) { this._l.push([String(k), String(v)]); this._sync(); }
    delete(k) { this._l = this._l.filter(function (p) { return p[0] !== k; }); this._sync(); }
    get(k) { for (var p of this._l) if (p[0] === k) return p[1]; return null; }
    getAll(k) { return this._l.filter(function (p) { return p[0] === k; }).map(function (p) { return p[1]; }); }
    has(k) { return this.get(k) !== null; }
    set(k, v) { var f = false; k = String(k); v = String(v); this._l = this._l.filter(function (p) { if (p[0] !== k) return true; if (f) return false; p[1] = v; f = true; return true; }); if (!f) this._l.push([k, v]); this._sync(); }
    sort() { this._l.sort(function (a, b) { return a[0] < b[0] ? -1 : a[0] > b[0] ? 1 : 0; }); this._sync(); }
    forEach(f, t) { for (var p of this._l) f.call(t, p[1], p[0], this); }
    keys() { return this._l.map(function (p) { return p[0]; }); }
    values() { return this._l.map(function (p) { return p[1]; }); }
    entries() { return this._l.map(function (p) { return [p[0], p[1]]; }); }
    [Symbol.iterator]() { return this.entries()[Symbol.iterator](); }
    toString() { return this._l.map(function (p) { return enc(p[0]) + '=' + enc(p[1]); }).join('&'); }
  }
  Object.defineProperty(Array.prototype, Symbol.iterator, { value: function () { var a = this, i = 0; return { next: function () { return i < a.length ? { value: a[i++], done: false } : { value: undefined, done: true }; } }; }, writable: true, configurable: true, enumerable: false });
  g.URLSearchParams = URLSearchParams;
  var DEFPORT = { 'http:': '80', 'https:': '443', 'ftp:': '21', 'ws:': '80', 'wss:': '443' };
  function normPath(p) {
    var out = [], parts = p.split('/');
    for (var i = 0; i < parts.length; i++) {
      var s = parts[i];
      if (s === '..') { if (out.length > 1) out.pop(); if (i === parts.length - 1) out.push(''); }
      else if (s === '.') { if (i === parts.length - 1) out.push(''); }
      else out.push(s);
    }
    var r = out.join('/'); return r[0] === '/' ? r : '/' + r;
  }
  class URL {
    constructor(u, base) {
      u = String(u).trim();
      var m = /^([a-zA-Z][a-zA-Z0-9+.\-]*:)(.*)$/.exec(u);
      if (!m) {
        if (base === undefined) throw new TypeError("Failed to construct 'URL': Invalid URL");
        var b = base instanceof URL ? base : new URL(base);
        if (u[0] === '#') u = b.pathname + b.search + u;
        else if (u[0] === '?') u = b.pathname + u;
        else if (u.slice(0, 2) === '//') u = b.protocol + u;
        else if (u[0] !== '/') u = b.pathname.slice(0, b.pathname.lastIndexOf('/') + 1) + u;
        if (u.slice(0, 2) !== '//' && u.indexOf(':') < 0 || u[0] === '/' && u[1] !== '/') u = b.protocol + '//' + b.host + u; else if (u.indexOf(':') < 0) u = b.protocol + u;
        m = /^([a-zA-Z][a-zA-Z0-9+.\-]*:)(.*)$/.exec(u);
      }
      this.protocol = m[1].toLowerCase(); var rest = m[2], h = '';
      var hi = rest.indexOf('#'); if (hi >= 0) { h = rest.slice(hi); rest = rest.slice(0, hi); }
      var q = '', qi = rest.indexOf('?'); if (qi >= 0) { q = rest.slice(qi); rest = rest.slice(0, qi); }
      this.username = ''; this.password = ''; this.hostname = ''; this.port = '';
      if (rest.slice(0, 2) === '//') {
        rest = rest.slice(2); var si = rest.indexOf('/'), auth = si < 0 ? rest : rest.slice(0, si); rest = si < 0 ? '' : rest.slice(si);
        var at = auth.lastIndexOf('@'); if (at >= 0) { var cred = auth.slice(0, at).split(':'); this.username = cred[0]; this.password = cred[1] || ''; auth = auth.slice(at + 1); }
        var pi = auth.lastIndexOf(':'); if (pi >= 0 && auth.indexOf(']') < pi) { this.port = auth.slice(pi + 1); auth = auth.slice(0, pi); }
        if (this.port === DEFPORT[this.protocol]) this.port = '';
        this.hostname = auth.toLowerCase();
        if (!this.hostname && this.protocol !== 'file:') throw new TypeError("Failed to construct 'URL': Invalid URL");
        this.pathname = normPath(rest || '/');
      } else this.pathname = rest;
      this.search = q.length > 1 ? q : ''; this.hash = h.length > 1 ? h : '';
      this._sp = null;
    }
    get host() { return this.hostname + (this.port ? ':' + this.port : ''); }
    get origin() { return DEFPORT[this.protocol] !== undefined ? this.protocol + '//' + this.host : 'null'; }
    get href() { return this.protocol + (this.hostname || this.protocol === 'file:' ? '//' : '') + (this.username ? this.username + (this.password ? ':' + this.password : '') + '@' : '') + this.host + this.pathname + this.search + this.hash; }
    get searchParams() { if (!this._sp) { this._sp = new URLSearchParams(this.search); this._sp._u = this; } return this._sp; }
    _setSearch(s) { this.search = s ? '?' + s : ''; }
    toString() { return this.href; }
    toJSON() { return this.href; }
    static canParse(u, b) { try { new URL(u, b); return true; } catch (e) { return false; } }
  }
  g.URL = URL;

  /* ---- AbortController ---- */
  class AbortSignal {
    constructor() { this.aborted = false; this.reason = undefined; this.onabort = null; this._l = []; }
    addEventListener(t, f) { if (t === 'abort') this._l.push(f); }
    removeEventListener(t, f) { this._l = this._l.filter(function (x) { return x !== f; }); }
    throwIfAborted() { if (this.aborted) throw this.reason; }
    _abort(r) {
      if (this.aborted) return; this.aborted = true;
      if (r === undefined) { r = new Error('The operation was aborted.'); r.name = 'AbortError'; }
      this.reason = r; var e = { type: 'abort', target: this };
      if (typeof this.onabort === 'function') this.onabort(e); for (var f of this._l.slice()) f.call(this, e);
    }
    static abort(r) { var s = new AbortSignal(); s._abort(r); return s; }
    static timeout(ms) { var s = new AbortSignal(); setTimeout(function () { var e = new Error('The operation timed out.'); e.name = 'TimeoutError'; s._abort(e); }, ms); return s; }
  }
  g.AbortSignal = AbortSignal;
  g.AbortController = class AbortController { constructor() { this.signal = new AbortSignal(); } abort(r) { this.signal._abort(r); } };

  /* ---- observers, matchMedia, customElements, misc ---- */
  g.IntersectionObserver = class IntersectionObserver {
    constructor(cb, o) { this._cb = cb; this._t = []; this.root = null; this.rootMargin = '0px'; this.thresholds = [0]; }
    observe(el) {   /* no scroll tracking: every observed element is reported as visible once (so lazy loaders run) */
      this._t.push(el); var self = this;
      setTimeout(function () { if (self._t.indexOf(el) >= 0) self._cb([{ target: el, isIntersecting: true, intersectionRatio: 1, time: Date.now(), boundingClientRect: el.getBoundingClientRect ? el.getBoundingClientRect() : {}, rootBounds: null, intersectionRect: {} }], self); }, 0);
    }
    unobserve(el) { this._t = this._t.filter(function (x) { return x !== el; }); }
    disconnect() { this._t = []; }
    takeRecords() { return []; }
  };
  g.ResizeObserver = class ResizeObserver {
    constructor(cb) { this._cb = cb; this._t = []; }
    observe(el) { this._t.push(el); var self = this; setTimeout(function () { if (self._t.indexOf(el) >= 0) { var r = el.getBoundingClientRect ? el.getBoundingClientRect() : { width: 0, height: 0 }; self._cb([{ target: el, contentRect: r, borderBoxSize: [{ inlineSize: r.width, blockSize: r.height }], contentBoxSize: [{ inlineSize: r.width, blockSize: r.height }] }], self); } }, 0); }
    unobserve(el) { this._t = this._t.filter(function (x) { return x !== el; }); }
    disconnect() { this._t = []; }
  };
  g.MutationObserver = class MutationObserver { constructor(cb) { this._cb = cb; } observe() {} disconnect() {} takeRecords() { return []; } };
  g.PerformanceObserver = class PerformanceObserver { constructor() {} observe() {} disconnect() {} };
  g.matchMedia = function (q) {
    var w = g.innerWidth || 1024, h = g.innerHeight || 768, res = true, m;
    String(q).split(/\s+and\s+/).forEach(function (c) {
      c = c.replace(/[()]/g, '').trim();
      if (m = /^(min|max)-width\s*:\s*([\d.]+)px$/.exec(c)) { res = res && (m[1] === 'min' ? w >= +m[2] : w <= +m[2]); }
      else if (m = /^(min|max)-height\s*:\s*([\d.]+)px$/.exec(c)) { res = res && (m[1] === 'min' ? h >= +m[2] : h <= +m[2]); }
      else if (/^prefers-color-scheme\s*:\s*dark$/.test(c) || /^prefers-reduced-motion\s*:\s*reduce$/.test(c) || /^hover\s*:\s*none$/.test(c) || /^pointer\s*:\s*(coarse|none)$/.test(c)) res = false;
      else if (/^orientation\s*:\s*portrait$/.test(c)) res = h >= w;
      else if (/^orientation\s*:\s*landscape$/.test(c)) res = w > h;
    });
    return { matches: res, media: String(q), onchange: null, addEventListener: function () {}, removeEventListener: function () {}, addListener: function () {}, removeListener: function () {}, dispatchEvent: function () { return true; } };
  };
  var ce = {};
  g.customElements = { define: function (n, c) { if (ce[n]) throw new Error("NotSupportedError: '" + n + "' has already been defined"); ce[n] = c; }, get: function (n) { return ce[n]; }, whenDefined: function (n) { return Promise.resolve(ce[n]); }, upgrade: function () {} };
  if (typeof g.requestIdleCallback === 'undefined') { g.requestIdleCallback = function (f) { return setTimeout(function () { f({ didTimeout: false, timeRemaining: function () { return 10; } }); }, 1); }; g.cancelIdleCallback = function (i) { clearTimeout(i); }; }
  if (typeof g.reportError === 'undefined') g.reportError = function (e) { console.error(e); };
  if (g.performance) { missing(g.performance, 'mark', function () { return {}; }); missing(g.performance, 'measure', function () { return {}; }); missing(g.performance, 'getEntriesByName', function () { return []; }); missing(g.performance, 'getEntriesByType', function () { return []; }); }

  /* ---- fetch / Headers / Response / Request / FormData / Blob / XMLHttpRequest (asynchronous host callback, or the synchronous one in the CLI) ---- */
  class Headers {
    constructor(init) { this._m = {}; if (init) { if (init instanceof Headers) init = init._m; if (Array.isArray(init)) for (var p of init) this.append(p[0], p[1]); else for (var k of Object.keys(init)) this.append(k, init[k]); } }
    append(k, v) { k = String(k).toLowerCase(); this._m[k] = this._m[k] !== undefined ? this._m[k] + ', ' + v : String(v); }
    set(k, v) { this._m[String(k).toLowerCase()] = String(v); }
    get(k) { var v = this._m[String(k).toLowerCase()]; return v === undefined ? null : v; }
    has(k) { return this._m[String(k).toLowerCase()] !== undefined; }
    delete(k) { delete this._m[String(k).toLowerCase()]; }
    forEach(f, t) { for (var k of Object.keys(this._m)) f.call(t, this._m[k], k, this); }
    entries() { var m = this._m; return Object.keys(m).sort().map(function (k) { return [k, m[k]]; }); }
    keys() { return this.entries().map(function (e) { return e[0]; }); }
    values() { return this.entries().map(function (e) { return e[1]; }); }
    [Symbol.iterator]() { return this.entries()[Symbol.iterator](); }
  }
  g.Headers = Headers;
  /* bodies are JavaScript strings that hold the raw bytes (__bstr / __bytes convert; __blen is the byte length) */
  function bodyStr(p) { if (p === undefined || p === null) return ''; if (typeof p === 'string') return p; if (p instanceof URLSearchParams) return p.toString(); if (p._s !== undefined) return p._s; if (p instanceof g.ArrayBuffer || g.ArrayBuffer.isView(p)) return g.__bstr(p); return String(p); }
  g.Blob = class Blob {
    constructor(parts, o) { this._s = (parts || []).map(bodyStr).join(''); this.type = (o && o.type) || ''; this.size = g.__blen(this._s); }
    text() { return Promise.resolve(this._s); }
    arrayBuffer() { return Promise.resolve(g.__bytes(this._s)); }
    bytes() { return Promise.resolve(new g.Uint8Array(g.__bytes(this._s))); }
    slice(a, b, t) { return new g.Blob([g.__bytes(this._s).slice(a, b)], { type: t || '' }); }
  };
  g.File = class File extends g.Blob { constructor(parts, name, o) { super(parts, o); this.name = name; this.lastModified = Date.now(); } };
  g.FormData = class FormData {
    constructor() { this._l = []; }
    append(k, v) { this._l.push([String(k), v]); } set(k, v) { this.delete(k); this.append(k, v); } delete(k) { this._l = this._l.filter(function (p) { return p[0] !== k; }); }
    get(k) { for (var p of this._l) if (p[0] === k) return p[1]; return null; } getAll(k) { return this._l.filter(function (p) { return p[0] === k; }).map(function (p) { return p[1]; }); } has(k) { return this.get(k) !== null; }
    entries() { return this._l.map(function (p) { return [p[0], p[1]]; }); } forEach(f, t) { for (var p of this._l) f.call(t, p[1], p[0], this); }
    [Symbol.iterator]() { return this.entries()[Symbol.iterator](); }
  };
  class Response {
    constructor(body, init) {
      init = init || {}; this._b = bodyStr(body);
      this.status = init.status === undefined ? 200 : init.status; this.statusText = init.statusText || ''; this.ok = this.status >= 200 && this.status < 300;
      this.headers = new Headers(init.headers); this.url = init.url || ''; this.type = 'basic'; this.redirected = false; this.bodyUsed = false;
    }
    text() { this.bodyUsed = true; return Promise.resolve(this._b); }
    json() { var b = this._b; this.bodyUsed = true; return new Promise(function (res, rej) { try { res(JSON.parse(b)); } catch (e) { rej(e); } }); }
    blob() { return Promise.resolve(new g.Blob([this._b], { type: this.headers.get('content-type') || '' })); }
    arrayBuffer() { this.bodyUsed = true; return Promise.resolve(g.__bytes(this._b)); }
    bytes() { this.bodyUsed = true; return Promise.resolve(new g.Uint8Array(g.__bytes(this._b))); }
    formData() { return Promise.reject(new Error('Response.formData() is not supported')); }
    clone() { return new Response(this._b, { status: this.status, statusText: this.statusText, headers: this.headers, url: this.url }); }
    static json(d, init) { var r = new Response(JSON.stringify(d), init); r.headers.set('content-type', 'application/json'); return r; }
    static error() { var r = new Response('', { status: 0 }); r.type = 'error'; return r; }
  }
  g.Response = Response;
  g.Request = class Request { constructor(i, init) { init = init || {}; if (i instanceof g.Request) { init = Object.assign({ method: i.method, headers: i.headers, body: i.body, credentials: i.credentials, mode: i.mode, signal: i.signal }, init); i = i.url; } this.url = String(i); this.method = (init.method || 'GET').toUpperCase(); this.headers = new Headers(init.headers); this.body = init.body === undefined ? null : init.body; this.signal = init.signal || null; this.credentials = init.credentials || 'same-origin'; this.mode = init.mode || 'cors'; } clone() { return new g.Request(this); } };
  /* Starts a request and calls cb(result) later (result: { status, body, headers, url, error }; status 0 = network failure).
   * Returns an id for g.__fetchAbort, or 0. With an asynchronous host (MiniBrowser) the page keeps running meanwhile. */
  function doFetch(method, url, body, headers, cb) {
    var h = []; for (var e of new Headers(headers).entries()) h.push(e[0] + ': ' + e[1]);
    var b = body === undefined || body === null ? null : bodyStr(body);
    if (g.__fetchStart) {
      var id = g.__fetchStart(method, url, b, h.join('\n'), cb);
      if (id > 0) return id;
      setTimeout(function () { cb({ status: 0, error: 'the request could not be started' }); }, 0);
      return 0;
    }
    var r = g.__fetch(method, url, b, h.join('\n'));
    setTimeout(function () { cb(r); }, 0);
    return 0;
  }
  function parseHeaders(r, into) {
    String(r.headers || '').split('\n').forEach(function (l) { var i = l.indexOf(':'); if (i > 0) into[l.slice(0, i).trim().toLowerCase()] = l.slice(i + 1).trim(); });
    if (r.contentType && !into['content-type']) into['content-type'] = r.contentType;
  }
  /* ---- CORS (v0.15): the script layer decides, the host only moves bytes. Same-origin requests go straight through; for a cross-origin
   * URL the Origin header is sent, a preflight (OPTIONS) is made for non-simple requests, and the response is checked against
   * Access-Control-Allow-Origin / -Credentials; only safelisted and exposed response headers stay visible. credentials decides
   * about cookies ("x-mwe-nocookie" tells the host). Redirects are followed by the host and only the final response is checked. ---- */
  var SAFE_REQ = ['accept', 'accept-language', 'content-language', 'content-type'];
  var SAFE_RES = ['cache-control', 'content-language', 'content-length', 'content-type', 'expires', 'last-modified', 'pragma'];
  var preCache = {};
  function docOrigin() { try { return String(g.location.origin); } catch (e) { return 'null'; } }
  function isSimple(method, names, hdr) {
    if (['GET', 'HEAD', 'POST'].indexOf(method) < 0) return false;
    for (var i = 0; i < names.length; i++) {
      if (SAFE_REQ.indexOf(names[i]) < 0) return false;
      if (names[i] === 'content-type') { var t = String(hdr[names[i]]).split(';')[0].trim().toLowerCase(); if (t !== 'application/x-www-form-urlencoded' && t !== 'multipart/form-data' && t !== 'text/plain') return false; }
    }
    return true;
  }
  function listOf(v) { return String(v || '').split(',').map(function (x) { return x.trim().toLowerCase(); }).filter(function (x) { return x; }); }
  function corsFetch(o, cb) {
    var method = String(o.method || 'GET').toUpperCase(), cred = o.credentials || 'same-origin', mode = o.mode || 'cors';
    var me = docOrigin(), u = null, handle = { id: 0, dead: false, abort: function () { this.dead = true; if (this.id) g.__fetchAbort(this.id); this.id = 0; } };
    try { u = new URL(String(o.url), String(g.location.href)); } catch (e) { }
    var same = !u || (u.protocol === 'file:' && g.location.protocol === 'file:') || (me !== 'null' && u.origin === me);
    var hdr = {}, names = [];
    for (var e of new Headers(o.headers).entries()) { var n = e[0].toLowerCase(); if (n === 'origin' || n.indexOf('x-mwe-') === 0) continue; hdr[n] = e[1]; names.push(n); }
    var sendCk = cred === 'include' || (cred === 'same-origin' && same);
    function go(m, extra, body, ck, done) {
      var h = {}, k;
      for (k in extra) h[k] = extra[k];
      if (!ck) h['x-mwe-nocookie'] = '1';
      handle.id = doFetch(m, o.url, body, h, function (r) { handle.id = 0; if (!handle.dead) done(r); });
    }
    function fail(msg) { setTimeout(function () { if (!handle.dead) cb({ status: 0, error: msg }); }, 0); return handle; }
    if (same) {
      var h0 = {}; for (var k0 in hdr) h0[k0] = hdr[k0];
      if (u && u.protocol !== 'file:' && method !== 'GET' && method !== 'HEAD') h0['origin'] = me;
      go(method, h0, o.body, sendCk, cb);
      return handle;
    }
    if (mode === 'same-origin') return fail('CORS: cross-origin request blocked (mode is same-origin)');
    var simple = isSimple(method, names, hdr);
    if (mode === 'no-cors') {
      if (!simple) return fail('CORS: no-cors mode only allows simple requests');
      var h1 = {}; for (var k1 in hdr) h1[k1] = hdr[k1]; h1['origin'] = me;
      go(method, h1, o.body, sendCk, function (r) { cb(r && r.status ? { status: 200, opaque: true, body: '', headers: '', url: '' } : r); });
      return handle;
    }
    /* mode cors */
    function originOk(hm) {
      var a = hm['access-control-allow-origin'];
      if (a === undefined) return 'the response has no Access-Control-Allow-Origin header';
      if (a === '*') { if (sendCk) return "Access-Control-Allow-Origin is '*' but credentials are included"; }
      else if (a !== me) return "Access-Control-Allow-Origin is '" + a + "', not '" + me + "'";
      if (sendCk && hm['access-control-allow-credentials'] !== 'true') return 'Access-Control-Allow-Credentials is not true';
      return '';
    }
    function actual() {
      var h2 = {}; for (var k2 in hdr) h2[k2] = hdr[k2]; h2['origin'] = me;
      go(method, h2, o.body, sendCk, function (r) {
        if (!r || r.status === 0) { cb(r); return; }
        var hm = {}; parseHeaders(r, hm);
        var why = originOk(hm);
        if (why) { cb({ status: 0, error: 'CORS: ' + why }); return; }
        var show = SAFE_RES.concat(listOf(hm['access-control-expose-headers'])), star = hm['access-control-expose-headers'] === '*' && !sendCk, keep = [];
        String(r.headers || '').split('\n').forEach(function (l) { var i = l.indexOf(':'); if (i > 0 && (star || show.indexOf(l.slice(0, i).trim().toLowerCase()) >= 0)) keep.push(l); });
        var r2 = {}; for (var k3 in r) r2[k3] = r[k3]; r2.headers = keep.join('\n'); cb(r2);
      });
    }
    if (simple) { actual(); return handle; }
    var custom = names.filter(function (n) { return SAFE_REQ.indexOf(n) < 0 || n === 'content-type' && !isSimple('POST', ['content-type'], hdr); }).sort();
    var key = me + ' ' + String(o.url) + ' ' + method + ' ' + custom.join(',') + ' ' + sendCk, hit = preCache[key];
    if (hit && hit > Date.now()) { actual(); return handle; }
    var ph = { 'origin': me, 'access-control-request-method': method };
    if (custom.length) ph['access-control-request-headers'] = custom.join(',');
    go('OPTIONS', ph, null, false, function (r) {
      if (!r || r.status === 0) { cb(r); return; }
      var hm = {}; parseHeaders(r, hm);
      if (r.status < 200 || r.status > 299) { cb({ status: 0, error: 'CORS: the preflight response status is ' + r.status }); return; }
      var why = originOk(hm);
      if (why) { cb({ status: 0, error: 'CORS preflight: ' + why }); return; }
      var ms = listOf(hm['access-control-allow-methods']), wild = !sendCk;
      if (method !== 'GET' && method !== 'HEAD' && method !== 'POST' && ms.indexOf(method.toLowerCase()) < 0 && !(wild && ms.indexOf('*') >= 0)) { cb({ status: 0, error: 'CORS preflight: method ' + method + ' is not allowed' }); return; }
      var hs = listOf(hm['access-control-allow-headers']);
      for (var i = 0; i < custom.length; i++) if (hs.indexOf(custom[i]) < 0 && !(wild && hs.indexOf('*') >= 0 && custom[i] !== 'authorization')) { cb({ status: 0, error: 'CORS preflight: header ' + custom[i] + ' is not allowed' }); return; }
      var age = parseInt(hm['access-control-max-age'], 10);
      preCache[key] = Date.now() + 1000 * Math.min(isNaN(age) ? 5 : age, 600);
      actual();
    });
    return handle;
  }
  g.fetch = function (input, init) {
    return new Promise(function (resolve, reject) {
      var req = input instanceof g.Request ? input : new g.Request(input, init), sig = (init && init.signal) || req.signal;
      if (sig && sig.aborted) { reject(sig.reason); return; }
      var hd = null, done = false, onabort = null;
      hd = corsFetch({ method: req.method, url: req.url, body: req.body, headers: req.headers, credentials: req.credentials, mode: req.mode }, function (r) {
        if (done) return; done = true;
        if (sig && onabort) sig.removeEventListener('abort', onabort);
        if (!r || r.status === 0) { reject(new TypeError('Failed to fetch: ' + ((r && r.error) || 'network error'))); return; }
        if (r.opaque) { var o = new Response('', { status: 0 }); o.type = 'opaque'; resolve(o); return; }
        var h = {}; parseHeaders(r, h);
        var rs = new Response(r.body, { status: r.status, statusText: r.statusText || '', headers: h, url: r.url || req.url });
        try { var ru = new URL(rs.url, String(g.location.href)); if (ru.protocol !== 'file:' && ru.origin !== docOrigin()) rs.type = 'cors'; } catch (e) { }
        resolve(rs);
      });
      if (sig && !done) {
        onabort = function () { if (done) return; done = true; if (hd) hd.abort(); reject(sig.reason); };
        sig.addEventListener('abort', onabort);
      }
    });
  };
  g.XMLHttpRequest = class XMLHttpRequest {
    constructor() { this.readyState = 0; this.status = 0; this.statusText = ''; this.responseText = ''; this.response = null; this.responseType = ''; this.responseURL = ''; this.timeout = 0; this.withCredentials = false; this._h = {}; this._rh = {}; this._ev = {}; this.onload = this.onerror = this.onreadystatechange = this.onloadend = this.onabort = this.ontimeout = this.onprogress = this.onloadstart = null; this.upload = { addEventListener: function () {} }; }
    open(m, u) { this._m = String(m).toUpperCase(); this._u = String(u); this.readyState = 1; this._fire('readystatechange'); }
    setRequestHeader(k, v) { this._h[k] = v; }
    getResponseHeader(k) { var v = this._rh[String(k).toLowerCase()]; return v === undefined ? null : v; }
    getAllResponseHeaders() { var o = ''; for (var k of Object.keys(this._rh)) o += k + ': ' + this._rh[k] + '\r\n'; return o; }
    overrideMimeType() {}
    addEventListener(t, f) { (this._ev[t] = this._ev[t] || []).push(f); }
    removeEventListener(t, f) { this._ev[t] = (this._ev[t] || []).filter(function (x) { return x !== f; }); }
    _fire(t) { var e = { type: t, target: this, loaded: this.responseText.length, total: this.responseText.length, lengthComputable: true }, h = this['on' + t]; if (typeof h === 'function') h.call(this, e); for (var f of (this._ev[t] || []).slice()) f.call(this, e); }
    abort() {
      if (this._id) this._id.abort(); this._id = 0; if (this._tm) clearTimeout(this._tm);
      var was = this.readyState > 1 && this.readyState < 4 || this._sent && this.readyState < 4; this._aborted = true; this._sent = false;
      if (was) { this.readyState = 4; this._fire('readystatechange'); this._fire('abort'); this._fire('loadend'); }
      this.readyState = 0;
    }
    send(body) {
      var self = this; this._aborted = false; this._sent = true; this._fire('loadstart');
      this._id = corsFetch({ method: this._m, url: this._u, body: body, headers: this._h, credentials: this.withCredentials ? 'include' : 'same-origin', mode: 'cors' }, function (r) {
        if (self._aborted) return; self._sent = false; self._id = 0; if (self._tm) clearTimeout(self._tm);
        if (!r || r.status === 0) { self.readyState = 4; self._fire('readystatechange'); self._fire('error'); self._fire('loadend'); return; }
        parseHeaders(r, self._rh);
        self.status = r.status; self.statusText = r.statusText || ''; self.responseText = r.body; self.responseURL = r.url || self._u;
        self.response = self.responseType === 'json' ? (function () { try { return JSON.parse(r.body); } catch (e) { return null; } })() : self.responseType === 'arraybuffer' ? g.__bytes(r.body) : self.responseType === 'blob' ? new g.Blob([r.body], { type: self._rh['content-type'] || '' }) : r.body;
        self.readyState = 2; self._fire('readystatechange'); self.readyState = 3; self._fire('readystatechange'); self._fire('progress'); self.readyState = 4; self._fire('readystatechange');
        self._fire('load'); self._fire('loadend');
      });
      if (this.timeout > 0) this._tm = setTimeout(function () {
        if (self._aborted || self.readyState === 4) return; self._aborted = true; self._sent = false;
        if (self._id) self._id.abort(); self._id = 0;
        self.readyState = 4; self._fire('readystatechange'); self._fire('timeout'); self._fire('loadend');
      }, this.timeout);
    }
  };
  g.XMLHttpRequest.UNSENT = 0; g.XMLHttpRequest.OPENED = 1; g.XMLHttpRequest.HEADERS_RECEIVED = 2; g.XMLHttpRequest.LOADING = 3; g.XMLHttpRequest.DONE = 4;
  /* ---- Web Storage: localStorage / sessionStorage (a Proxy over an in-memory list; the host persists it) ---- */
  (function () {
    var QUOTA = 1572864, stores = [], timer = 0;   /* quota: 1.5 MiB of key + value bytes (UTF-8) per origin: the host stores at most 4 MiB of JSON */
    function bl(x) { return g.__blen(x); }
    function Storage() { throw new TypeError('Illegal constructor'); }
    Storage.prototype = {};
    def(Storage.prototype, 'constructor', Storage);
    function flush() {
      timer = 0;
      for (var i = 0; i < stores.length; i++) {
        var s = stores[i];
        if (s.dirty && s.persist) { s.dirty = false; var out = []; for (var j = 0; j < s.ks.length; j++) out.push([s.ks[j], s.vs[s.ks[j]]]); g.__storeSave(s.kind, s.origin, JSON.stringify(out)); }
      }
    }
    def(g, '__storeFlush', flush);
    function make(kind) {
      var origin = 'null';
      try { origin = String(g.location.origin); } catch (e) { }
      var st = { kind: kind, origin: origin, persist: origin !== 'null' && origin !== '', ks: [], vs: Object.create(null), size: 0, dirty: false };
      if (st.persist) {
        var j = g.__storeLoad(kind, origin);
        if (typeof j === 'string' && j) {
          try { var a = JSON.parse(j); for (var i = 0; i < a.length; i++) { var k = String(a[i][0]), v = String(a[i][1]); if (!(k in st.vs)) st.ks.push(k); else st.size -= bl(k) + bl(st.vs[k]); st.vs[k] = v; st.size += bl(k) + bl(v); } } catch (e) { st.ks = []; st.vs = Object.create(null); st.size = 0; }
        }
      }
      stores.push(st);
      function touch() { st.dirty = true; if (st.persist && !timer) timer = setTimeout(flush, 50); }
      var m = {
        getItem: function (k) { k = String(k); return k in st.vs ? st.vs[k] : null; },
        setItem: function (k, v) {
          if (arguments.length < 2) throw new TypeError("Failed to execute 'setItem' on 'Storage': 2 arguments required, but only " + arguments.length + ' present.');
          k = String(k); v = String(v);
          var old = k in st.vs ? st.vs[k] : null;
          var ns = st.size + (old === null ? bl(k) + bl(v) : bl(v) - bl(old));
          if (ns > QUOTA) { var e = new Error("Failed to execute 'setItem' on 'Storage': Setting the value of '" + k + "' exceeded the quota."); e.name = 'QuotaExceededError'; e.code = 22; throw e; }
          if (old === v) return;
          if (old === null) st.ks.push(k);
          st.vs[k] = v; st.size = ns; touch();
        },
        removeItem: function (k) { k = String(k); if (!(k in st.vs)) return; st.size -= bl(k) + bl(st.vs[k]); delete st.vs[k]; st.ks.splice(st.ks.indexOf(k), 1); touch(); },
        clear: function () { if (!st.ks.length) return; st.ks = []; st.vs = Object.create(null); st.size = 0; touch(); },
        key: function (n) { n = Math.floor(Number(n)) || 0; return n >= 0 && n < st.ks.length ? st.ks[n] : null; },
        toString: function () { return '[object Storage]'; }
      };
      var target = Object.create(Storage.prototype);
      return new Proxy(target, {
        get: function (t, k) {
          if (typeof k !== 'string') return undefined;
          if (k === 'length') return st.ks.length;
          if (Object.prototype.hasOwnProperty.call(m, k)) return m[k];
          if (k in st.vs) return st.vs[k];
          return k === 'constructor' ? Storage : Object.prototype[k];
        },
        set: function (t, k, v) { if (typeof k === 'string' && !Object.prototype.hasOwnProperty.call(m, k) && k !== 'length') m.setItem(k, v); return true; },
        has: function (t, k) { return typeof k === 'string' && (k in st.vs || Object.prototype.hasOwnProperty.call(m, k) || k === 'length'); },
        deleteProperty: function (t, k) { if (typeof k === 'string') m.removeItem(k); return true; },
        ownKeys: function () { return st.ks.slice(); }
      });
    }
    def(g, 'Storage', Storage);
    def(g, 'localStorage', make(0));
    def(g, 'sessionStorage', make(1));
  })();
  /* ---- IndexedDB (subset): databases live in one JSON document per origin that the host stores (kind 2) ---- */
  (function () {
    var MAXJSON = 3900000, state = null, origin = 'null', persist = false, dirty = false, timer = 0;
    function err(name, msg) { var e = new Error(msg || name); e.name = name; return e; }
    function load() {
      if (state) return;
      state = { dbs: {} };
      try { origin = String(g.location.origin); } catch (e) { }
      persist = origin !== 'null' && origin !== '';
      if (persist) { var j = g.__storeLoad(2, origin); if (typeof j === 'string' && j) { try { var s = JSON.parse(j); if (s && s.dbs) state = s; } catch (e) { } } }
    }
    function flushIdb() { timer = 0; if (dirty && persist && state) { dirty = false; g.__storeSave(2, origin, JSON.stringify(state)); } }
    var prevFlush = g.__storeFlush;
    def(g, '__storeFlush', function () { if (prevFlush) prevFlush(); flushIdb(); });
    function clone(v) { return v === undefined ? undefined : JSON.parse(JSON.stringify(v)); }
    /* keys: numbers < strings < arrays (Date and binary keys are not supported) */
    function kt(k) { return typeof k === 'number' ? 1 : typeof k === 'string' ? 2 : Array.isArray(k) ? 3 : 0; }
    function validKey(k) { var t = kt(k); if (!t || k !== k) return false; if (t === 3) for (var i = 0; i < k.length; i++) if (!validKey(k[i])) return false; return true; }
    function cmp(a, b) {
      var ta = kt(a), tb = kt(b);
      if (ta !== tb) return ta < tb ? -1 : 1;
      if (ta === 3) { for (var i = 0; i < a.length && i < b.length; i++) { var c = cmp(a[i], b[i]); if (c) return c; } return a.length - b.length; }
      return a < b ? -1 : a > b ? 1 : 0;
    }
    function getPath(v, p) {
      if (Array.isArray(p)) { var r = []; for (var i = 0; i < p.length; i++) { var x = getPath(v, p[i]); if (x === undefined) return undefined; r.push(x); } return r; }
      if (p === '') return v;
      var parts = String(p).split('.');
      for (var j = 0; j < parts.length; j++) { if (v === null || typeof v !== 'object') return undefined; v = v[parts[j]]; }
      return v;
    }
    function setPath(v, p, x) { var parts = p.split('.'); for (var i = 0; i < parts.length - 1; i++) { if (v[parts[i]] === null || typeof v[parts[i]] !== 'object') v[parts[i]] = {}; v = v[parts[i]]; } v[parts[parts.length - 1]] = x; }
    function validPath(p) { return typeof p === 'string' || (Array.isArray(p) && p.length > 0 && p.every(function (x) { return typeof x === 'string'; })); }

    class IDBKeyRange {
      constructor(l, u, lo, uo) { this.lower = l; this.upper = u; this.lowerOpen = !!lo; this.upperOpen = !!uo; }
      includes(k) { if (!validKey(k)) throw err('DataError', 'The parameter is not a valid key.'); return inRange(this, k); }
      static only(k) { if (!validKey(k)) throw err('DataError', 'The parameter is not a valid key.'); return new IDBKeyRange(k, k, false, false); }
      static lowerBound(k, o) { if (!validKey(k)) throw err('DataError', 'The parameter is not a valid key.'); return new IDBKeyRange(k, undefined, o, true); }
      static upperBound(k, o) { if (!validKey(k)) throw err('DataError', 'The parameter is not a valid key.'); return new IDBKeyRange(undefined, k, true, o); }
      static bound(l, u, lo, uo) {
        if (!validKey(l) || !validKey(u)) throw err('DataError', 'The parameter is not a valid key.');
        if (cmp(l, u) > 0 || (cmp(l, u) === 0 && (lo || uo))) throw err('DataError', 'The lower key is greater than the upper key.');
        return new IDBKeyRange(l, u, lo, uo);
      }
    }
    function inRange(r, k) {
      if (!r) return true;
      if (r.lower !== undefined) { var c = cmp(k, r.lower); if (c < 0 || (c === 0 && r.lowerOpen)) return false; }
      if (r.upper !== undefined) { var d = cmp(k, r.upper); if (d > 0 || (d === 0 && r.upperOpen)) return false; }
      return true;
    }
    function toRange(q) {
      if (q === undefined || q === null) return null;
      if (q instanceof IDBKeyRange) return q;
      return IDBKeyRange.only(q);
    }

    function mkEvent(target, type, extra) {
      var ev = { type: type, target: target, currentTarget: target, defaultPrevented: false, bubbles: false, cancelable: type === 'error', preventDefault: function () { this.defaultPrevented = true; }, stopPropagation: function () { } };
      if (extra) for (var k in extra) ev[k] = extra[k];
      return ev;
    }
    function fire(target, type, extra) {
      var ev = mkEvent(target, type, extra), h = target['on' + type];
      try {
        if (typeof h === 'function') h.call(target, ev);
        var l = target._l && target._l[type];
        if (l) for (var i = 0; i < l.length; i++) l[i].call(target, ev);
      } catch (e) { ev.threw = e; if (g.console && g.console.error) g.console.error(e); }
      return ev;
    }
    function listen(o) {
      o._l = {};
      o.addEventListener = function (t, f) { (this._l[t] = this._l[t] || []).push(f); };
      o.removeEventListener = function (t, f) { var l = this._l[t]; if (l) this._l[t] = l.filter(function (x) { return x !== f; }); };
      return o;
    }
    function nameList(get) { var a = get(); a.contains = function (n) { return a.indexOf(n) >= 0; }; a.item = function (i) { return i < a.length ? a[i] : null; }; return a; }

    function Req(source, tx) {
      this.result = undefined; this.error = null; this.source = source || null; this.transaction = tx || null; this.readyState = 'pending';
      this.onsuccess = null; this.onerror = null; listen(this);
    }

    /* ---- transactions: requests run one per timer tick, writes are rolled back on abort ---- */
    function Tx(db, names, mode) {
      this.db = db; this.mode = mode; this.error = null; this.oncomplete = null; this.onerror = null; this.onabort = null;
      this._names = names; this._q = []; this._done = false; this._pend = false; this._snap = null; this._after = null; this._stores = {}; listen(this);
      this._kick();
    }
    var TP = Tx.prototype;
    Object.defineProperty(TP, 'objectStoreNames', { get: function () { return nameList(this._list.bind(this)); } });
    TP._rec = function () { var r = state.dbs[this.db.name]; if (!r) throw err('InvalidStateError', 'The database was deleted.'); return r; };
    TP._list = function () { if (this._names) return this._names.slice(); var r = state.dbs[this.db.name]; return r ? Object.keys(r.st).sort() : []; };
    TP._write = function () { if (this.mode === 'readonly') throw err('ReadOnlyError', 'The transaction is read-only.'); if (this._snap === null) this._snap = JSON.stringify(state.dbs[this.db.name] || null); };
    TP._kick = function () { if (this._pend || this._done) return; this._pend = true; var self = this; setTimeout(function () { self._step(); }, 0); };
    TP._enq = function (req, fn) {
      if (this._done) throw err('TransactionInactiveError', 'The transaction has finished.');
      this._q.push({ req: req, fn: fn }); this._kick();
    };
    TP._step = function () {
      this._pend = false;
      if (this._done) return;
      var op = this._q.shift();
      if (!op) { this._commit(); return; }
      var ok = true, res;
      try { res = op.fn(); } catch (e) { ok = false; op.req.error = e; }
      op.req.readyState = 'done';
      if (ok) {
        op.req.result = res;
        var ev = fire(op.req, 'success');
        if (ev.threw) { this._abort(err('AbortError', 'A request handler threw an exception.')); return; }
      } else {
        var ee = fire(op.req, 'error');
        if (ee.threw || !ee.defaultPrevented) { this._abort(op.req.error); return; }
      }
      this._kick();
    };
    TP._finish = function (okay) { this._done = true; var a = this._after; this._after = null; if (a) a(okay); };
    TP._commit = function () {
      if (this._snap !== null) {
        var json = JSON.stringify(state);
        if (g.__blen(json) > MAXJSON) { this._abort(err('QuotaExceededError', 'The database for this origin is too large (limit about 3.9 MB).')); return; }
        dirty = true; if (!timer) timer = setTimeout(flushIdb, 50);
      }
      this._done = true;
      fire(this, 'complete');
      var a = this._after; this._after = null;
      if (a) a(true);
    };
    TP._abort = function (e) {
      if (this._done) return;
      this._done = true; this.error = e || null;
      if (this._snap !== null) { var r = JSON.parse(this._snap); if (r === null) delete state.dbs[this.db.name]; else state.dbs[this.db.name] = r; }
      var q = this._q; this._q = [];
      for (var i = 0; i < q.length; i++) { q[i].req.error = err('AbortError', 'The transaction was aborted.'); q[i].req.readyState = 'done'; fire(q[i].req, 'error'); }
      var a = this._after; this._after = null;
      if (a) a(false);
      fire(this, 'abort');
    };
    TP.abort = function () { if (this._done) throw err('InvalidStateError', 'The transaction has already finished.'); this._abort(null); };
    TP.objectStore = function (n) {
      n = String(n);
      if (this._done) throw err('InvalidStateError', 'The transaction has finished.');
      if (this._list().indexOf(n) < 0) throw err('NotFoundError', "The object store '" + n + "' was not found.");
      return this._stores[n] || (this._stores[n] = new Store(this, n));
    };

    /* ---- object stores and indexes ---- */
    function Store(tx, name) {
      this.transaction = tx; this.name = name;
    }
    var SP = Store.prototype;
    Object.defineProperty(SP, 'indexNames', { get: function () { return nameList(function () { return Object.keys(this._s().ix).sort(); }.bind(this)); } });
    Object.defineProperty(SP, 'keyPath', { get: function () { return this._s().kp; } });
    Object.defineProperty(SP, 'autoIncrement', { get: function () { return this._s().ai; } });
    SP._s = function () { var r = this.transaction._rec(), s = r.st[this.name]; if (!s) throw err('InvalidStateError', 'The object store was deleted.'); return s; };
    SP._req = function (fn) { var r = new Req(this, this.transaction); this.transaction._enq(r, fn); return r; };
    function find(recs, key) { var lo = 0, hi = recs.length; while (lo < hi) { var m = (lo + hi) >> 1; if (cmp(recs[m][0], key) < 0) lo = m + 1; else hi = m; } return lo; }
    function ikeys(ix, val) {
      var k = getPath(val, ix.kp);
      if (k === undefined) return [];
      if (ix.m && Array.isArray(k)) { var out = []; for (var i = 0; i < k.length; i++) if (validKey(k[i]) && !out.some(function (o) { return cmp(o, k[i]) === 0; })) out.push(k[i]); return out; }
      return validKey(k) ? [k] : [];
    }
    function entries(s, ix, range) {
      var out = [], i, j;
      for (i = 0; i < s.r.length; i++) {
        if (!ix) { if (inRange(range, s.r[i][0])) out.push({ k: s.r[i][0], p: s.r[i][0], v: s.r[i][1] }); continue; }
        var ks = ikeys(ix, s.r[i][1]);
        for (j = 0; j < ks.length; j++) if (inRange(range, ks[j])) out.push({ k: ks[j], p: s.r[i][0], v: s.r[i][1] });
      }
      if (ix) out.sort(function (a, b) { return cmp(a.k, b.k) || cmp(a.p, b.p); });
      return out;
    }
    function store(self, val, key, add) {
      var s = self._s(), tx = self.transaction;
      tx._write();
      val = clone(val);
      var k;
      if (s.kp !== null) {
        if (key !== undefined) throw err('DataError', 'The object store uses in-line keys and the key parameter was provided.');
        k = getPath(val, s.kp);
        if (k === undefined) {
          if (!s.ai || typeof s.kp !== 'string') throw err('DataError', 'Evaluating the object store\'s key path did not yield a value.');
          if (val === null || typeof val !== 'object') throw err('DataError', 'The value is not an object.');
          k = s.nk; setPath(val, s.kp, k);
        }
      } else if (key === undefined) {
        if (!s.ai) throw err('DataError', 'The object store uses out-of-line keys and has no key generator and the key parameter was not provided.');
        k = s.nk;
      } else k = key;
      if (!validKey(k)) throw err('DataError', 'The key is not valid.');
      if (typeof k === 'number' && s.ai && k >= s.nk) s.nk = Math.floor(k) + 1;
      var i = find(s.r, k), exists = i < s.r.length && cmp(s.r[i][0], k) === 0;
      if (exists && add) throw err('ConstraintError', 'A record with the given key already exists in the object store.');
      for (var n in s.ix) {
        var ix = s.ix[n]; if (!ix.u) continue;
        var mine = ikeys(ix, val);
        for (var j = 0; j < s.r.length; j++) {
          if (cmp(s.r[j][0], k) === 0) continue;
          var theirs = ikeys(ix, s.r[j][1]);
          for (var a = 0; a < mine.length; a++) for (var b = 0; b < theirs.length; b++) if (cmp(mine[a], theirs[b]) === 0) throw err('ConstraintError', "Unable to add or modify data: the unique index '" + n + "' would be violated.");
        }
      }
      if (exists) s.r[i][1] = val; else s.r.splice(i, 0, [k, val]);
      return k;
    }
    SP.put = function (v, key) { var self = this; this.transaction._write(); return this._req(function () { return store(self, v, key, false); }); };
    SP.add = function (v, key) { var self = this; this.transaction._write(); return this._req(function () { return store(self, v, key, true); }); };
    SP.get = function (q) { var self = this, r = toRange(q); if (!r) throw err('DataError', 'The parameter is not a valid key.'); return this._req(function () { var e = entries(self._s(), null, r); return e.length ? clone(e[0].v) : undefined; }); };
    SP.getKey = function (q) { var self = this, r = toRange(q); if (!r) throw err('DataError', 'The parameter is not a valid key.'); return this._req(function () { var e = entries(self._s(), null, r); return e.length ? e[0].p : undefined; }); };
    SP.getAll = function (q, n) { var self = this, r = toRange(q); return this._req(function () { var e = entries(self._s(), null, r), o = []; for (var i = 0; i < e.length && (!n || i < n); i++) o.push(clone(e[i].v)); return o; }); };
    SP.getAllKeys = function (q, n) { var self = this, r = toRange(q); return this._req(function () { var e = entries(self._s(), null, r), o = []; for (var i = 0; i < e.length && (!n || i < n); i++) o.push(e[i].p); return o; }); };
    SP.count = function (q) { var self = this, r = toRange(q); return this._req(function () { return entries(self._s(), null, r).length; }); };
    SP.delete = function (q) {
      var self = this, r = toRange(q); if (!r) throw err('DataError', 'The parameter is not a valid key.');
      this.transaction._write();
      return this._req(function () { var s = self._s(); s.r = s.r.filter(function (x) { return !inRange(r, x[0]); }); return undefined; });
    };
    SP.clear = function () { var self = this; this.transaction._write(); return this._req(function () { self._s().r = []; return undefined; }); };
    SP.openCursor = function (q, dir) { return openCursor(this, null, toRange(q), dir, false); };
    SP.openKeyCursor = function (q, dir) { return openCursor(this, null, toRange(q), dir, true); };
    SP.createIndex = function (name, kp, opt) {
      var tx = this.transaction; name = String(name);
      if (tx.mode !== 'versionchange') throw err('InvalidStateError', 'The database is not running a version change transaction.');
      if (!validPath(kp)) throw err('SyntaxError', 'The keyPath argument contains an invalid key path.');
      var s = this._s(); if (s.ix[name]) throw err('ConstraintError', 'An index with the specified name already exists.');
      opt = opt || {};
      if (Array.isArray(kp) && opt.multiEntry) throw err('InvalidAccessError', 'The keyPath argument was an array and the multiEntry option is true.');
      tx._write();
      var ix = s.ix[name] = { kp: kp, u: !!opt.unique, m: !!opt.multiEntry };
      if (ix.u) { var seen = []; for (var i = 0; i < s.r.length; i++) { var ks = ikeys(ix, s.r[i][1]); for (var j = 0; j < ks.length; j++) { if (seen.some(function (x) { return cmp(x, ks[j]) === 0; })) { delete s.ix[name]; throw err('ConstraintError', 'Unable to create the unique index: existing records contain duplicates.'); } seen.push(ks[j]); } } }
      return new Index(this, name);
    };
    SP.deleteIndex = function (name) {
      var tx = this.transaction; name = String(name);
      if (tx.mode !== 'versionchange') throw err('InvalidStateError', 'The database is not running a version change transaction.');
      var s = this._s(); if (!s.ix[name]) throw err('NotFoundError', 'The index was not found.');
      tx._write(); delete s.ix[name];
    };
    SP.index = function (name) { name = String(name); if (!this._s().ix[name]) throw err('NotFoundError', "The index '" + name + "' was not found."); return new Index(this, name); };

    function Index(st, name) { this.objectStore = st; this.name = name; }
    var IP = Index.prototype;
    Object.defineProperty(IP, 'keyPath', { get: function () { return this._ix().kp; } });
    Object.defineProperty(IP, 'unique', { get: function () { return this._ix().u; } });
    Object.defineProperty(IP, 'multiEntry', { get: function () { return this._ix().m; } });
    IP._ix = function () { var ix = this.objectStore._s().ix[this.name]; if (!ix) throw err('InvalidStateError', 'The index was deleted.'); return ix; };
    IP._req = function (fn) { var r = new Req(this, this.objectStore.transaction); this.objectStore.transaction._enq(r, fn); return r; };
    IP._e = function (r) { return entries(this.objectStore._s(), this._ix(), r); };
    IP.get = function (q) { var self = this, r = toRange(q); if (!r) throw err('DataError', 'The parameter is not a valid key.'); return this._req(function () { var e = self._e(r); return e.length ? clone(e[0].v) : undefined; }); };
    IP.getKey = function (q) { var self = this, r = toRange(q); if (!r) throw err('DataError', 'The parameter is not a valid key.'); return this._req(function () { var e = self._e(r); return e.length ? e[0].p : undefined; }); };
    IP.getAll = function (q, n) { var self = this, r = toRange(q); return this._req(function () { var e = self._e(r), o = []; for (var i = 0; i < e.length && (!n || i < n); i++) o.push(clone(e[i].v)); return o; }); };
    IP.getAllKeys = function (q, n) { var self = this, r = toRange(q); return this._req(function () { var e = self._e(r), o = []; for (var i = 0; i < e.length && (!n || i < n); i++) o.push(e[i].p); return o; }); };
    IP.count = function (q) { var self = this, r = toRange(q); return this._req(function () { return self._e(r).length; }); };
    IP.openCursor = function (q, dir) { return openCursor(this.objectStore, this.name, toRange(q), dir, false); };
    IP.openKeyCursor = function (q, dir) { return openCursor(this.objectStore, this.name, toRange(q), dir, true); };

    /* ---- cursors: the matching entries are listed when the cursor is opened, values are read again on update/delete ---- */
    function openCursor(st, ixname, range, dir, keyOnly) {
      dir = dir === undefined ? 'next' : String(dir);
      if (['next', 'nextunique', 'prev', 'prevunique'].indexOf(dir) < 0) throw new TypeError("The provided value '" + dir + "' is not a valid enum value of type IDBCursorDirection.");
      var tx = st.transaction, req = new Req(ixname === null ? st : new Index(st, ixname), tx), list = null, pos = -1;
      var cur = { direction: dir, source: req.source, request: req };
      function load() {
        var s = st._s(), ix = ixname === null ? null : s.ix[ixname];
        list = entries(s, ix, range);
        if (dir.slice(0, 4) === 'prev') list.reverse();
        if (dir.slice(-6) === 'unique') list = list.filter(function (e, i) { return i === 0 || cmp(e.k, list[i - 1].k) !== 0; });
      }
      function show() {
        if (pos >= list.length) { req.result = null; return null; }
        var e = list[pos];
        cur.key = e.k; cur.primaryKey = e.p;
        if (!keyOnly) cur.value = clone(e.v);
        req.result = cur; return cur;
      }
      function step(n, target) {
        req.readyState = 'pending'; req.result = undefined;
        tx._enq(req, function () {
          if (list === null) load();
          for (var i = 0; i < n; i++) pos++;
          if (target !== undefined) { var back = dir.slice(0, 4) === 'prev'; while (pos < list.length && (back ? cmp(list[pos].k, target) > 0 : cmp(list[pos].k, target) < 0)) pos++; }
          return show();
        });
      }
      cur.continue = function (key) { if (req.readyState !== 'done' || req.result !== cur) throw err('InvalidStateError', 'The cursor is not active.'); if (key !== undefined && !validKey(key)) throw err('DataError', 'The parameter is not a valid key.'); step(1, key); };
      cur.advance = function (n) { n = Math.floor(Number(n)); if (!(n > 0)) throw new TypeError('A count argument with value 0 (zero) was supplied, must be greater than 0.'); if (req.readyState !== 'done' || req.result !== cur) throw err('InvalidStateError', 'The cursor is not active.'); step(n); };
      cur.update = function (v) {
        if (keyOnly) throw err('InvalidStateError', 'The cursor is a key cursor.');
        var pk = cur.primaryKey, r2 = new Req(cur, tx);
        tx._write();
        tx._enq(r2, function () { var s = st._s(); if (s.kp !== null && cmp(getPath(v, s.kp), pk) !== 0) throw err('DataError', 'The effective key of the value differs from the cursor position.'); return store(st, v, s.kp !== null ? undefined : pk, false); });
        return r2;
      };
      cur.delete = function () { var pk = cur.primaryKey, r2 = new Req(cur, tx); tx._write(); tx._enq(r2, function () { var s = st._s(), i = find(s.r, pk); if (i < s.r.length && cmp(s.r[i][0], pk) === 0) s.r.splice(i, 1); return undefined; }); return r2; };
      step(1);
      return req;
    }

    /* ---- connections ---- */
    function DB(name, version) {
      this.name = name; this.version = version; this._closed = false; this._vtx = null; this.onversionchange = null; this.onclose = null; this.onerror = null; this.onabort = null; listen(this);
    }
    Object.defineProperty(DB.prototype, 'objectStoreNames', { get: function () { var r = state.dbs[this.name]; return nameList(function () { return r ? Object.keys(r.st).sort() : []; }); } });
    DB.prototype.close = function () { this._closed = true; };
    DB.prototype.transaction = function (names, mode) {
      if (this._closed) throw err('InvalidStateError', 'The database connection is closing.');
      if (this._vtx && !this._vtx._done) throw err('InvalidStateError', 'A version change transaction is running.');
      names = Array.isArray(names) ? names.map(String) : [String(names)];
      mode = mode === undefined ? 'readonly' : String(mode);
      if (mode !== 'readonly' && mode !== 'readwrite') throw new TypeError("The provided value '" + mode + "' is not a valid enum value of type IDBTransactionMode.");
      if (!names.length) throw err('InvalidAccessError', 'The storeNames parameter is empty.');
      var r = state.dbs[this.name];
      for (var i = 0; i < names.length; i++) if (!r || !r.st[names[i]]) throw err('NotFoundError', "One of the specified object stores was not found.");
      return new Tx(this, names, mode);
    };
    DB.prototype.createObjectStore = function (name, opt) {
      var tx = this._vtx; name = String(name); opt = opt || {};
      if (!tx || tx._done) throw err('InvalidStateError', 'The database is not running a version change transaction.');
      var r = tx._rec();
      if (r.st[name]) throw err('ConstraintError', 'An object store with the specified name already exists.');
      var kp = opt.keyPath === undefined ? null : opt.keyPath;
      if (kp !== null && !validPath(kp)) throw err('SyntaxError', 'The keyPath option is not a valid key path.');
      if (opt.autoIncrement && (kp === '' || Array.isArray(kp))) throw err('InvalidAccessError', 'The autoIncrement option was set but the keyPath option was empty or an array.');
      tx._write();
      r.st[name] = { kp: kp, ai: !!opt.autoIncrement, nk: 1, ix: {}, r: [] };
      return tx.objectStore(name);
    };
    DB.prototype.deleteObjectStore = function (name) {
      var tx = this._vtx; name = String(name);
      if (!tx || tx._done) throw err('InvalidStateError', 'The database is not running a version change transaction.');
      var r = tx._rec(); if (!r.st[name]) throw err('NotFoundError', 'The object store was not found.');
      tx._write(); delete r.st[name]; delete tx._stores[name];
    };

    var idb = {
      open: function (name, ver) {
        name = String(name);
        if (ver !== undefined) { ver = Math.floor(Number(ver)); if (!(ver >= 1)) throw new TypeError("Failed to execute 'open' on 'IDBFactory': The version provided must be a positive integer."); }
        var req = new Req(null, null); req.onupgradeneeded = null; req.onblocked = null;
        setTimeout(function () {
          load();
          var rec = state.dbs[name], cur = rec ? rec.v : 0, nv = ver === undefined ? (cur || 1) : ver;
          req.readyState = 'done';
          if (nv < cur) { req.error = err('VersionError', 'The requested version (' + nv + ') is less than the existing version (' + cur + ').'); fire(req, 'error'); return; }
          var db = new DB(name, nv);
          if (nv === cur) { req.result = db; fire(req, 'success'); return; }
          var before = rec ? JSON.stringify(rec) : 'null';
          if (!rec) rec = state.dbs[name] = { v: 0, st: {} };
          rec.v = nv;
          var tx = new Tx(db, null, 'versionchange');
          tx._snap = before; db._vtx = tx; req.transaction = tx; req.result = db;
          tx._after = function (okay) {
            db._vtx = null; req.readyState = 'done';
            if (okay) { req.result = db; fire(req, 'success'); } else { db._closed = true; req.result = undefined; req.error = err('AbortError', 'The upgrade transaction was aborted.'); fire(req, 'error'); }
          };
          var ev = fire(req, 'upgradeneeded', { oldVersion: cur, newVersion: nv });
          if (ev.threw) tx._abort(err('AbortError', 'The upgradeneeded handler threw an exception.'));
        }, 0);
        return req;
      },
      deleteDatabase: function (name) {
        name = String(name);
        var req = new Req(null, null);
        setTimeout(function () {
          load(); var rec = state.dbs[name], old = rec ? rec.v : 0;
          if (rec) { delete state.dbs[name]; dirty = true; if (!timer) timer = setTimeout(flushIdb, 50); }
          req.readyState = 'done'; req.result = undefined; fire(req, 'success', { oldVersion: old, newVersion: null });
        }, 0);
        return req;
      },
      databases: function () { load(); return Promise.resolve(Object.keys(state.dbs).sort().map(function (n) { return { name: n, version: state.dbs[n].v }; })); },
      cmp: function (a, b) { if (!validKey(a) || !validKey(b)) throw err('DataError', 'The parameter is not a valid key.'); return cmp(a, b); }
    };
    def(g, 'indexedDB', idb);
    def(g, 'IDBKeyRange', IDBKeyRange);
    def(g, 'IDBFactory', function IDBFactory() { throw new TypeError('Illegal constructor'); });
    def(g, 'IDBDatabase', DB); def(g, 'IDBTransaction', Tx); def(g, 'IDBObjectStore', Store); def(g, 'IDBIndex', Index); def(g, 'IDBRequest', Req); def(g, 'IDBOpenDBRequest', Req);
  })();
})(typeof globalThis !== 'undefined' ? globalThis : this);
