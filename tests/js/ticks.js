function log(s) { console.log(s); }
setTimeout(function () { log('t1'); Promise.resolve().then(function () { log('m1'); }).then(function () { log('m1b'); }); }, 0);
setTimeout(function () { log('t2'); queueMicrotask(function () { log('m2'); }); }, 0);
setTimeout(async function () { log('t3'); await null; log('m3'); }, 0);
var n = 0;
var id = setInterval(function () { n++; log('i' + n); Promise.resolve().then(function () { log('mi' + n); }); if (n === 2) clearInterval(id); }, 5);
setTimeout(function () {
  var p = Promise.reject(new Error('x'));
  p.catch(function () { log('caught'); });
  log('t4');
}, 20);
setTimeout(function () { log('end'); }, 30);
log('sync');
