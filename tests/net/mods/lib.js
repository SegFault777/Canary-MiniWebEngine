const L = globalThis.__log || (globalThis.__log = []);
export function log(x) { L.push(x); }
export function dump() { return L.join('|'); }
