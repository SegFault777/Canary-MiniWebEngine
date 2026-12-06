import { log } from './lib.js';
log('tla:start');
await new Promise(function (r) { setTimeout(r, 20); });
await null;
export const tla = 'T';
log('tla:done');
