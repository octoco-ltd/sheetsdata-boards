// Press every button of setup.html against a pretend Fern: node test/page.js
const assert = require('assert'), fs = require('fs'), path = require('path');
const html = fs.readFileSync(path.join(__dirname, '../main/setup.html'), 'utf8');
const script = html.split('<script>')[1].split('</script>')[0];
const posts = [], elements = {}, box = {}, actions = [...html.matchAll(/data-act="(\w+)"/g)].map(m => m[1]);
for (const [, name] of html.matchAll(/<(?:input|select)[^>]* name="(\w+)"/g)) elements[name] = {value: ''};
const buttons = actions.map(act => ({dataset: {act}, disabled: false}));
const form = {elements, querySelectorAll: s => s === 'button' ? buttons : buttons.filter(b => b.dataset.act !== 'save')};
const document = {forms: [form], querySelector: s => box[s] ??= {textContent: ''}};
class FormData {
  *[Symbol.iterator]() { for (const k in elements) if (k !== 'clear') yield [k, elements[k].value]; }
}
const status = 'nonce=0123456789abcdef0123456789abcdef&left=300&port=1883&mode=res&error=None.&points=-' +
  '&ssid=%42%C3%BC%72%6F&host=%62&user=%75&name=%46%26%47';
const fetch = async (url, options) => {
  if (url === '/status') return {text: async () => status};
  assert(url === '/action' && options.method === 'POST');
  posts.push(Object.fromEntries(options.body));
  return {ok: true, text: async () => 'Done.'};
};
new Function('document', 'fetch', 'FormData', 'setInterval', script)(document, fetch, FormData, () => {});
setTimeout(async () => {
  assert(elements.ssid.value === 'Büro' && elements.name.value === 'F&G' && buttons.every(b => !b.disabled));
  for (const button of buttons) {
    if (button.dataset.act === 'save') form.onsubmit({preventDefault() {}}); else button.onclick();
    await new Promise(done => setTimeout(done, 5));
  }
  const known = {nonce: '0123456789abcdef0123456789abcdef', mode: 'res'};
  assert.deepStrictEqual(posts, actions.map(action => action !== 'save' ? {...known, action} :
    {...known, action, ssid: 'Büro', pass: '', host: 'b', port: '1883', user: 'u', password: '', name: 'F&G'}));
  console.log('The page sends what setup expects for', actions.join(', ') + '.');
}, 20);
