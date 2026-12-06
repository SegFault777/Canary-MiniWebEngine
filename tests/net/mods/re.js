import { log } from './lib.js';
export * from './b.js';
export { add as sum, counter as c2 } from './b.js';
export * as bns from './b.js';
export { default as bdef } from './b.js';
log('re');
