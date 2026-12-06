import { log } from './lib.js';
log('b:start');
export let counter = 0;
export function inc() { counter += 1; }
export const add = (x, y) => x + y;
export default function () { return 'def-b'; }
export { add as plus };
export var v1 = 1, v2 = 2;
export const { p, q: [r0, r1] } = { p: 'P', q: ['R0', 'R1'] };
export class K { static n() { return 'K.n'; } }
log('b:end');
