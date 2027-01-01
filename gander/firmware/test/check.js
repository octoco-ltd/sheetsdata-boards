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
  assert.doesNotMatch(say({feed:0,wall:0}), /Runs from|12 V IN|off the wall|all magnet|Watches/);
  assert.match(say({rev:1,wall:0,magnet:0}), /Has not seen its wall magnet/);
  assert.match(say({rev:1,wall:0,magnet:1}), /Watches the wall/);
  assert.doesNotMatch(say({rev:1,wall:1,magnet:1}), /Watches the wall|Has not seen/);
  assert.match(say({last:9}), /Last trigger: the lid or the wall/);
  assert.match(say({last:3}), /Last trigger: zone 3/);
  assert.doesNotMatch(say({last:0}), /Last trigger/);
  assert.match(say({log:[[12,'refused',3],[13,'alarm',2],[14,'battery_low',0],[15,'battery_test_due',7]]}),
    /15 battery test due 7, 14 battery low, 13 alarm \(zone 2\), 12 refused \(the battery is low/);
  assert.match(say({refusal:9}), /no door, window or motion detector is ticked for Arm home/);
  assert.match(say({ill:4}), /LoRa radio does not work/);
  assert.match(say({ill:5}), /network did not start/);
  assert.match(say({online:1}), /· Connected to the MQTT broker/);
  assert.match(say({online:0}), /Not connected to the MQTT broker/);
  const made = fs.readFileSync('CMakeLists.txt','utf8').match(/PROJECT_VER "([^"]+)"/)[1];
  assert.match(say({rev:1}), new RegExp(`Firmware ${made.replace('.','\\.')} on board revision B`));
  assert.match(say({ill:1,battery:0}), /charger does not answer/);
  assert.doesNotMatch(say({ill:1,battery:0}), /No battery/);
  assert.match(say({ill:2,battery:8000}), /chip that measures the supplies/);
  assert.match(say({ill:3,battery:7000}), /charger does not start/);
  assert.match(say({ill:0,battery:2500}), /No battery, or its protection/);
  assert.doesNotMatch(say({ill:0,battery:6100}), /No battery|does not/);
  assert.match(say({weak:1}), /fills the battery slowly/);
  assert.match(say({weak:2}), /cannot charge the battery/);
  assert.match(say({small:1}), /siren drew too little/);
  assert.doesNotMatch(say({weak:0,small:0}), /charger|siren drew/);
}
// The form says what is wrong before the panel refuses it.
{
  const script = fs.readFileSync('main/setup.html','utf8').match(/function wrong\(\)\{[\s\S]*?\n\}\n/)[0];
  const ask = (texts, rows) => require('vm').runInNewContext(
    `const all=()=>texts.map(value=>({type:'text',value}));const $=()=>({children:rows.map(r=>({querySelectorAll:()=>r.map(value=>({value}))}))});${script};wrong()`, {texts, rows});
  assert.equal(ask(['home','pass word 1'], [['Front door','1'],['','0']]), '');
  assert.match(ask(['Café'], [['Door','1']]), /accents/);
  assert.match(ask(['home'], [['','0'],['','0']]), /at least one zone/);
  assert.match(ask(['home'], [['Door','1'],[' ','2']]), /zone 2 a name/);
  for (const sign of '"\\{}%') assert.match(ask(['home'], [['Door '+sign,'1']]), /cannot hold/);
}
console.log('20 discovery records, retained state and 14 decoder vectors passed.');
