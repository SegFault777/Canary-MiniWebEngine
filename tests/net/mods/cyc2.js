import { one } from './cyc1.js';
import { log } from './lib.js';
export function two() { return 'two'; }
log('cyc2 body: ' + one());
