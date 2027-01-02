// The light's own page with a made-up browser: what does it say when? Needs Node; run.sh leaves it out without it.
const html = require("fs").readFileSync(__dirname + "/../main/page.html", "utf8"), script = html.match(/<script>([^]*)<\/script>/)[1]
let failed = 0, done = 0
const check = (what, ok) => { done++; if (!ok) { failed++; console.log("FAIL the page:", what) } }
const settle = () => new Promise(r => setImmediate(() => setImmediate(r)))
async function main() {
  let clock = 0, answer, again
  const n = {}, t = {}, a = {}
  const fetch = () => answer == "silence" ? new Promise(() => {}) : answer == "away" ? Promise.reject(new Error()) : Promise.resolve({ json: () => Promise.resolve(answer) })
  const show = async (x, ms) => { answer = x; clock += ms; again(); await settle() }
  const good = { state: "ok", co2_ppm: 812, temperature_c: 22.4, humidity_percent: 46, age_s: 3, unaired_h: 14 }
  answer = good
  new Function("n", "t", "a", "fetch", "setInterval", "Date", script)(n, t, a, fetch, (f, ms) => { again = f; check("asks every half a minute", ms == 30000) }, { now: () => clock })
  await settle(); check("shows the number", n.textContent == 812 && t.textContent.includes("about 22 \u00b0C") && t.textContent.includes("46 %") && !a.textContent)
  await show({ ...good, unaired_h: 167 }, 30000); check("a week isn't over", !a.textContent)
  await show({ ...good, unaired_h: 168 }, 30000); check("a week without fresh air", n.textContent == 812 && a.textContent.includes("Open the window"))
  await show({ state: "sensor fault", co2_ppm: null }, 30000); check("no old number after a fault", n.textContent == "?" && t.textContent.includes("doesn't answer") && !a.textContent)
  await show({ state: "reads too low", co2_ppm: null }, 30000); check("reads too low", n.textContent == "?" && t.textContent.includes("fresh air"))
  await show({ state: "no reading yet", co2_ppm: null }, 30000); check("no reading yet", n.textContent == "?" && t.textContent.includes("No reading"))
  await show(good, 30000); await show("away", 30000); check("no old number when the light is away", n.textContent == "?")
  await show(good, 30000); for (let i = 0; i < 4; i++) await show("silence", 30000); check("no old number when the light is silent", n.textContent == "?")
  await show(good, 30000); check("and back", n.textContent == 812)
  console.log(done + " checks, " + failed + " failed"); process.exit(failed ? 1 : 0)
}
main()
