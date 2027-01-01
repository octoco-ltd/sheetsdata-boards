const fs = require('fs');
const assert = require('assert').strict;
const decode = require('vm').runInNewContext(fs.readFileSync('lorawan-decoder.js','utf8')+'\ndecodeUplink');
const [walk, state, ...lines] = fs.readFileSync(process.argv[2],'utf8').trim().split('\n');
console.log(walk);
assert.equal(JSON.parse(state).panel, 'armed_away');
const ids = new Set();
for (const cfg of lines.splice(0,20).map(JSON.parse)) {
  assert.equal(cfg.state_topic,'gander/0123456789ab/state');
  assert.equal(cfg.availability_topic,'gander/0123456789ab/availability');
  if (cfg.command_topic) assert.equal(cfg.command_topic,'gander/0123456789ab/ha');
  if (cfg.command_topic && cfg.mode!=='password') assert.equal(cfg.code,'REMOTE_CODE');
  if (cfg.mode==='password') {
    assert(!('min' in cfg) && !('pattern' in cfg) && cfg.max===8);
    assert.equal(cfg.value_template,"{{ '' }}");
    assert(!cfg.optimistic && !cfg.retain);
  }
  ids.add(cfg.unique_id);
}
assert.equal(ids.size,20);
const events = ['alarm','tamper','mains_lost','battery_low','armed','disarmed','wrong_code','fault','restored','bypass','refused','cleared','alive','battery_test_due'];
const modes = ['disarmed','arming','armed_away','armed_home','pending','triggered'];
assert.equal(lines.splice(14).length,7);
assert.equal(lines.length,14);
lines.forEach((line,i)=>{
  const bytes = [...Buffer.from(line,'hex')];
  const out = decode({bytes, fPort:10});
  assert.deepEqual({...out.data}, {event:events[i],panel:modes[(i+1)%6],zone:8,mains:true,
    low:false,trouble:true,sequence:0xf1020304,battery_mv:8010});
  assert(decode({bytes,fPort:11}).errors);
  assert(decode({bytes:bytes.slice(1),fPort:10}).errors);
});
// Both pages name the supply and the wall.
for (const page of ['control','setup']) {
  const script = fs.readFileSync(`main/${page}.html`,'utf8').match(/function show\(v\)\{[\s\S]*?\n\}\n/)[0];
  const cell = {};
  const show = require('vm').runInNewContext(`const $=id=>cell[id]??={};${script};show`, {cell});
  const say = more => { show({panel:'disarmed',ready:1,log:null,...more}); return cell.summary.textContent; };
  assert.match(say({feed:1}), /Runs from USB/);
  assert.match(say({feed:2,wall:1}), /Runs from the 12 V adapter.*off the wall/);
  assert.match(say({feed:3}), /12 V IN is wrong or too weak/);
  assert.doesNotMatch(say({feed:0,wall:0}), /Runs from|12 V IN|off the wall/);
}
console.log('20 discovery records, retained state and 14 decoder vectors passed.');
