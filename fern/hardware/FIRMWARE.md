# Fern · Rev B firmware contract

This contract describes the firmware and release in the firmware package for ESP32-C3-WROOM-02-N4, 4 MB flash, target `esp32c3`, ESP-IDF v5.5.7. See the [schematic](Fern.pdf) and [design](DESIGN.md). Board timing, electrical margins and energy use await bench measurements. Defaults below assume a local MQTT broker, the default Home Assistant discovery prefix, a protected pack always fitted and a SEN0193 probe.

## Board bindings

| GPIO | U1 pad | Function |
|---|---|---|
| 0 | 18 | SOIL, ADC1 channel 0 |
| 1 | 17 | SENSE, high enables Q4/Q3, idle low |
| 2, 8 | 16, 7 | Leave both boot straps as inputs with external pull-ups. |
| 3 | 15 | VBAT_ADC, ADC1 channel 3, half of BAT |
| 4, 9 | 3, 8 | KEY, wired together, active low. Both must be inputs. Wake on 4 only. IO9 low at power-on or EN reset selects download with IO8 high. |
| 5 | 4 | USB_N, external pull-up, low when Q5 senses VBUS |
| 6, 7 | 5, 6 | SCL and SDA, open drain at 100 kHz with external 3.3 kΩ pull-ups |
| 10 | 10 | High lights D1 via Q7. Keep low on USB and when idle. |
| 18, 19 | 13, 14 | Native USB D− and D+ |
| 20, 21 | 11, 12 | UART0 RX and TX on TP2 and TP3, 3.3 V logic |

EN is pad 2 on TP1. TP4 is ground. Supply is pad 1 and ground is on pads 9 and 19. See the [module pin and boot tables](https://documentation.espressif.com/esp32-c3-wroom-02_datasheet_en.pdf#page=10).

## Wake, sleep and power policy

1. **Qualify power.** First action after every wake, including reset, is to disable the USB pad and D+ pull-up. Do this at the first firmware-controlled opportunity, before console initialization. Use the second-stage bootloader’s before-init hook. ROM execution precedes this hook. Disable automatic USB console startup and use UART0 for diagnostics. Keep ROM download available and do not burn USB-disable eFuses. Leave IO18/19 high impedance without pulls. The [reset pull-up](https://documentation.espressif.com/esp32-c3_datasheet_en.pdf#page=17) can feed C1 through D2. R23 is 10 kΩ and C1 + C13 nominally give 101 ms. Never use IO5 for a cable decision until at least 150 ms after disabling USB. Use 300 ms here, including after a real unplug, then require a stable level for 20 ms. Enable USB only if IO5 is still low. If IO5 keeps changing past 500 ms, assume attached for suppression, leave the PHY disabled and recheck before sleeping. A GPIO wake cause alone proves nothing about the cable.
2. **During that wait**, keep brownout reset active, set IO1/10 low, release I²C and, except on an unexpected reset, start timing KEY with 20 ms debounce. Disable internal pulls on externally biased and analog pins. On a deep-sleep wake restore RTC state with a version and checksum. A reset starts a fresh session. Treat power-on, external pin, USB and JTAG resets as power or user actions. On every other non-sleep reset, including software, unknown, watchdog, panic and brownout, restore checked RTC history if available, limit the remaining air and brownout waits to 900 s and 3600 s respectively, make time sync due, count a failure and set the next slot 900 s ahead. Go directly to sleep before setup, service or reporting. For this first sleep only, with valid BAT at or above 3300 mV, set the full 900 s timer even on USB or under radio inhibit. Mask cable wake (IO5). Arm WAKE (IO4) only if released and unlocked. A held or locked key leaves only the timer. Empty or invalid BAT instead uses the protective sleep below. Resume normal wake rules after this sleep, even if the retry pause continues. This depends on the reset reason reported by the chip. A true loss of power can erase RTC history. On normal boots poll the key at 5 ms intervals. Count a latched IO4 wake already released when the application starts as a tap if unlocked. Invalid RTC state starts a fresh session with a sample due immediately unless the unexpected-reset delay applies. Allow at least 300 ms from cell insertion for C11. Read BAT before light, probe, radio and feedback.
3. **Protect the cell.** Set low below 3700 mV and clear above 3800 mV. Below 3600 mV inhibit radio, setup and probe until at least 3700 mV. Continue 900 s voltage checks. For a confirmed reading below 3300 mV go dark and wait for cable insertion, rechecking hourly if USB is already present. On invalid BAT go dark and retry in three hours, also waking on insertion. Ignore KEY in both states. After brownout defer radio, probe, setup and the USB service window for one hour and require at least 3750 mV. At 3300 mV or above during an inhibit, continue sampling air and light where allowed. Keep the brownout delay in RTC memory when possible and apply it afresh on brownout reset. USB cannot override the hour or the voltage threshold. A resting voltage threshold cannot guarantee voltage under load.
4. **Choose mode.** Subject to power protection, a continuous five-second hold in the running application enters setup once per press. On a shorter press, report immediately on release if configured, bypassing ordinary delivery backoff once. During an unexpected-reset pause on battery, consume a tap or hold with light feedback only. Discard the gesture without queuing a report or opening setup. With USB detected and power ready, a new tap can request a report and a new hold can open setup during the pause. Cable insertion alone leaves the pause in place. An unconfigured unit still samples on schedule, including its first boot, and sleeps without starting the radio. Only a hold can open setup. Wait for the initial gesture before starting the radio. A press during an existing exchange is handled when that exchange finishes. Setup consumes button events until it closes. A timer wake samples every 900 s start-to-start. Preserve the regular deadline on a manual wake, coalesce coincident reports and skip missed slots. A newly confirmed cable opens a 60 s native Serial/JTAG service window on adequate BAT after pending work. Check BAT at five-second intervals while servicing USB. A due reading or button can pause service for requalification. The service deadline continues to run. Mask cable wake during setup and requalify USB on leaving it. In normal sleep with USB attached and valid BAT at or above 3300 mV, check within 60 s or at the earlier sample deadline. A short press with a cable also opens USB for 60 s when power is ready. Requalify after disabling the PHY at the end of the window. On removal suppress air readings for another 900 s from detection. Do the same after any start without trusted RTC history, because Fern may have been charging just before. While USB is present suppress air, soil percentage, battery percentage and software light codes. Fern comes out of the pot to charge, so its probe then hangs in the air. BAT then measures the charger node.
5. **Sleep.** Cut probe power in every exit path, stop MQTT and Wi-Fi, shut down U5, release the bus, disable USB and drive IO10 low. If USB was enabled repeat the full discharge wait before reading IO5. R20 and R25 hold the gates low when floating. Use the [IDF 5.5 deep-sleep timer and GPIO API](https://docs.espressif.com/projects/esp-idf/en/v5.5.7/esp32c3/api-reference/system/sleep_modes.html). Clear old wake sources. Arm low-level wake with `esp_deep_sleep_enable_gpio_wakeup` on currently high IO4 and IO5 only, subject to the power policy. Measure deadlines with the 64-bit RTC time, independent of SNTP. Disable automatic sleep pulls. Except on the initial fault sleep, recheck levels before sleep and process new edges. Normally mask a locked KEY until release, checking within 30 s without reopening setup. Mask an attached cable until removal. Retain next deadline, failed attempts, next eligible attempt, fault pause flag, session, sequence, low flags, cable state, air inhibit deadline, latest sample, pending hold lockout, discovery status and AP cache in RTC memory. Store only durable settings and identity in application NVS. ESP-IDF also manages its own PHY calibration. Use RAM storage for Wi-Fi.

## One-page setup

Use the station MAC as 12 lower-case hex digits without separators for `id`. The AP name is `Fern-` followed by its last four digits in upper case, retaining leading zeros, for example `Fern-03AF`. Use a unique random 16-character WPA2 key per unit, generated by the USB installer, provisioned to NVS and supplied privately with the unit. Preserve it across firmware updates. Do not derive it from the MAC. Keep it in the separate 16 KiB identity partition at 0x310000. With the key missing or invalid, keep setup closed.

On a five-second hold allowed by the power and retry rules, stop normal networking, start a 2.4 GHz SoftAP with DHCP and start a fixed 300 s timer when the AP comes up. Serve the single local page at `http://192.168.4.1/`. Redirect captive DNS there. Limit access to one client, use a session nonce for POSTs and disable forwarding. Use JavaScript on the page to show time remaining, current settings, calibration status and inline errors. Accept UTF-8 network and plant names without control characters. Other fields require printable ASCII. Prompt for a reload on a stale nonce. Show the most recent report error in plain words until success, with no passwords. Require a POST body below 1536 bytes, a current nonce and the local IPv4 Host header. Answer DNS A queries locally and redirect other HTTP hosts to the numeric address. Never echo stored passwords, put them in URLs or log them.

| Page controls | Behavior |
|---|---|
| Network and Wi-Fi password | Enter an SSID including hidden networks. Accept 1–32 SSID bytes and an 8–63 byte WPA2 passphrase. |
| Broker, user and broker password | Accept a DNS name up to 253 bytes or dotted decimal IPv4 and a separate optional port 1–65535, default 1883. Limit broker user to 64 bytes and password to 128 bytes. If a password is supplied, require a user. A user alone is valid. Allow anonymous access if both credentials are empty. Mask passwords. Keep a blank Wi-Fi password for the same SSID and a blank broker password for the same host, port and user. The explicit clear action removes the broker login. |
| Name and probe | Require a printable 1–48 byte name. Default to the AP name. Select SEN0193 or resistive explicitly. Reject all-space names. A mode change invalidates mismatched endpoints. |
| Dry and Wet | Each button takes five fresh probe readings with radio traffic paused as far as possible. Show median, spread and units. A new dry reading clears the old wet one. Capture dry first at the intended depth and wet after watering and draining. A saved dry reading can be completed on a later visit. |
| Save and Cancel | Validate and commit a versioned settings record atomically. Save can store incomplete calibration for raw readings. A bad pair must show an error. Keep the last valid configuration on cancellation, timeout or interrupted write. |

Save stops the AP after confirming storage to the browser. Attempt fresh discovery and a report immediately. Preserve settings and use backoff on connection failure. A new hold permits corrections. Cancel or expiry discards unsaved changes, shuts down the AP and resumes the schedule. Check BAT before each action and capture pulse and about every five seconds otherwise. Exit on low-voltage inhibit. Close after the active request unwinds, with short timeouts on network I/O. A successful Save allows another 100 ms for the reply. The owner should use USB for a long session with adequate BAT. At an assumed 100 mA, five minutes on battery costs about 8.3 mAh. Configuration uses no remote commands.

## Sampling

Use calibrated 12-bit ADC1 at 12 dB attenuation (ATTEN3). Discard the first conversion after changing channels. Unless specified otherwise, take the median of 15 samples spaced 1 ms apart. Bound each I²C transaction to 20 ms, recover a stuck bus once and retry a failed conversion once. Continue with other fields on failure.

**BAT.** Double the calibrated IO3 millivolts and apply any stored meter correction. Optional signed 32-bit identity entries `fern/mv3500` and `fern/mv4200` hold uncorrected doubled readings at exactly 3500 and 4200 mV, each within 200 mV of nominal. Use the straight line through both points. The default installer leaves them absent. Treat ADC failure, saturation or a result outside 2500–4400 mV as invalid. Repeat a whole acquisition once on invalid or below 3700 mV and use the second result. R15/R16 give 500 kΩ source resistance and C11 gives 50 ms. At full voltage the initial error allowance is 42.4 mV divider tolerance + 2 × 35 mV ADC + 2 × 50 nA × 500 kΩ leakage ≈ 162 mV, before board leakage and load sag. See [chip p. 57](https://documentation.espressif.com/esp32-c3_datasheet_en.pdf#page=57) and module DC characteristics p. 22. On battery interpolate and clamp 3600/3700/3850/4000/4200 mV to 0/20/50/80/100% of usable charge. This is a rough rested estimate.

**Light.** With D1 software drive off, start U5 first and overlap the other readings. At 7-bit address 0x10 use little-endian 16-bit words. Set 03h = 0000h to disable power saving. Write 00h per the table, wait 220 ms per range and read 04h. Use the shutdown bit while changing range and set bit 0 of 00h on every exit. See [Vishay 84286 pp. 6–9](https://www.vishay.com/docs/84286/veml7700.pdf) and [84323 pp. 3, 5, 9–10](https://www.vishay.com/docs/84323/designingveml7700.pdf).

| Gain at 100 ms | 00h running | lx/count | Selection |
|---|---|---:|---|
| ⅛ | 1000h | 0.5376 | Start here every wake. |
| ¼ | 1800h | 0.2688 | Retry only if the preceding count was ≤100. |
| 1 | 0000h | 0.0672 | Retry only if the quarter-gain count was ≤100. |

Keep raw count and gain. If gain 1 unexpectedly exceeds 100 lx, or either higher gain reaches 65535 counts, return to ⅛ once. Accept this last range without stepping up again. If saturated at minimum gain, return null lux with `light_sat`. Let x be count times the selected resolution. Above 1000 lx use `6.0135e-13*x^4 - 9.3924e-9*x^3 + 8.1488e-5*x^2 + 1.0023*x` with powers evaluated in floating point. Otherwise use x. Multiply afterward by the installed window factor, initially 1. Above 100,000 lx set lux to null and flag `light_sat`, preserving count and gain. At ⅛ gain with no window loss the first count beyond this limit is 40,656. Shield the detector from the charge light.

**Air.** At [SHT40-AD1F-R2](https://sensirion.com/media/documents/33FD6951/6555C40E/Sensirion_Datasheet_SHT4x.pdf) address 0x44 send FDh and wait 10 ms. Read two big-endian words T and H, each followed by its own CRC-8, polynomial 31h, initial FFh, no reflection or final XOR. Reject bad CRC. Use °C = −45 + 175 × T/65535 and %RH = clamp(−6 + 125 × H/65535, 0, 100). Leave the heater off.

**Probe.** J3 pins 1/2/3 are ground, switched BAT through 22 Ω and signal. Arm an independent 250 ms cutoff before raising IO1. Drop IO1 immediately on completion or error. Never drive IO0. Wait at least 500 ms between pulses during calibration.

- For SEN0193 allow 150 ms startup as a board assumption. DFRobot gives 3.3–5.5 V and nominal 5 mA but no guaranteed settling time. Compare two median groups starting 20 ms apart. Report the second group. Mark a difference above 30 mV unstable and both groups below 10 mV suspect. A disconnected probe may read zero. Verify 3.30 V or more at J3 under load on the bench. Firmware can only measure BAT and inhibit the switch. R10/R11 load the detector with 200 kΩ. Twice the IO0 reading estimates loaded signal voltage. Calibrate using IO0 millivolts.
- For resistive mode use isolated electrodes between 2 and 3 and a **10 kΩ shunt between 3 and 1 in the lead**. Pulse for 30 ms and take a 15-sample burst in the last 4 ms at 180 µs spacing. Reject a pulse reaching 31 ms. A zero ratio can be a valid dry reading. Use `r = IO0_mV / BAT_mV` for calibration. For r > 0, the electrode resistance estimate in ohms is `(10000 || 200000) × (1/(2r) − 1) − 22`, where the parallel value is 9523.81 Ω. Without the shunt, `100000 × BAT_mV / IO0_mV − 200022` applies, but wet soil then has little useful span. Never divide by zero. Conductivity depends on fertilizer as well as water.
- Require |wet − dry| ≥50 mV for SEN0193 or ≥0.015 in ratio mode, and greater than five times the larger endpoint spread (maximum minus minimum). Use `clamp(100 × (reading − dry)/(wet − dry), 0, 100)` for either slope. Reject invalid captures and publish null percentage for missing calibration, unstable data or while USB is present. `soil_mv` keeps the raw reading for tests on the bench. Recalibrate after moving the probe or changing soil.

## MQTT and discovery

Use [ESP-MQTT](https://docs.espressif.com/projects/esp-idf/en/v5.5.7/esp32c3/api-reference/protocols/mqtt.html) with MQTT 3.1.1, clean session, client ID `fern-<id>` and 15 s keepalive. Use plain TCP only on a trusted private LAN. Port 1883 carries credentials and readings in cleartext. Do not expose the broker to the internet. Limit each account to its state and discovery topics. No periodic online/offline will is needed for a sleeping node.

Publish **one** UTF-8 JSON object per report to `fern/<id>/state`, QoS 1, retain true. Always send all keys. Use JSON null for unavailable readings, never NaN or a previous value. Round percentages for battery and soil to whole numbers, temperature and relative humidity to one decimal place and lux to two.

```json
{"v":1,"id":"aabbccdd03af","session":"5a893dc1","seq":42,"ts":null,"soil_pct":54,"soil_mv":870,"temp_c":22.5,"rh_pct":51.2,"lux":432.8,"als_raw":805,"als_gain":0.125,"bat_mv":3850,"bat_pct":50,"low":false,"usb":false,"rssi_dbm":-61,"flags":["no_time"]}
```

`v` is the schema version. Use a random eight-hex session on cold start, retained through deep sleep, and increment the unsigned 32-bit `seq` once per sample, including skipped reports. Start a new session on wrap. Consumers deduplicate on id, session and seq. `ts` is sample time in Unix seconds UTC, null until synchronized. Disable the randomized startup delay and attempt SNTP at the IPv4 default gateway (which must itself serve NTP) on the first connection and then daily after a successful sync. Retry on eligible connections until synchronized. Only stamp samples taken with a clock at or after 2024-01-01 UTC. Do not wait for clock sync to publish. `als_raw` is the unsigned 16-bit count, `als_gain` a dimensionless multiplier. `soil_mv` is IO0 before doubling. `usb` and `low` are booleans. `flags` is an array of applicable strings or empty. Use `no_time`, `uncalibrated`, `probe_unstable`, `probe_zero`, `probe_error`, `air_inhibit`, `air_error`, `light_error` and `light_sat`. RSSI comes from the associated AP.

For [Home Assistant discovery](https://www.home-assistant.io/integrations/mqtt/#mqtt-discovery), publish one retained QoS 1 config for each row below before state on first connection, cold start, settings change and every 96 scheduled samples. Send discovery messages one at a time. Keep discovery due until all its packet IDs receive PUBACK. If any is missing, end the exchange before state. Refresh on the next eligible connection if interrupted. Use `homeassistant/<component>/fern_<id>_<key>/config`. Give all entries the same device identifiers and current user name. Set `expire_after` to 9000 seconds for all ten entities. [Retained replay](https://www.home-assistant.io/integrations/sensor.mqtt/#expire_after) on a reload can restart that timer with stale data. This is the complete temperature example.

```json
{"name":"Temperature","unique_id":"fern_aabbccdd03af_temp_c","state_topic":"fern/aabbccdd03af/state","qos":1,"expire_after":9000,"value_template":"{{ value_json.temp_c }}","device_class":"temperature","unit_of_measurement":"°C","state_class":"measurement","device":{"identifiers":["fern_aabbccdd03af"],"name":"Kitchen fern","model":"Fern Rev B"}}
```

| Key | Component | Name | Device class | Unit |
|---|---|---|---|---|
| soil_pct | sensor | Soil moisture | moisture | % |
| soil_mv | sensor | Probe ADC | voltage | mV |
| temp_c | sensor | Temperature | temperature | °C |
| rh_pct | sensor | Humidity | humidity | % |
| lux | sensor | Illuminance | illuminance | lx |
| bat_mv | sensor | Battery voltage | voltage | mV |
| bat_pct | sensor | Battery | battery | % |
| rssi_dbm | sensor | Signal strength | signal_strength | dBm |
| low | binary_sensor | Battery low | battery | — |
| usb | binary_sensor | USB power | plug | — |

Substitute key, name, unit and class for each numeric sensor. The [numeric template](https://www.home-assistant.io/integrations/sensor.mqtt/) maps null to unknown. For binary sensors omit unit and state class, use `{{ 'ON' if value_json.usb else 'OFF' }}` or the equivalent for `low` and set `payload_on` and `payload_off` to `ON` and `OFF`. Raw ALS, time, session, sequence and flags are diagnostics in JSON. Retained state is the last report, possibly stale during an outage. To retire a device, clear its retained config topics and state with zero-length retained publishes on that broker.

## Deadlines, feedback and charge

Try the cached BSSID and channel first. Without a cache or after a failed cached join, scan all channels and rank matches by signal. Obtain a DHCP lease without probing for conflicts, assuming the router manages a nonoverlapping pool. Resolve the broker, connect TCP, require successful CONNACK and publish. Allow 2000 ms for MQTT network operations. Disable automatic reconnect and set the reconnect interval to 100 ms to bound the MQTT task’s shutdown wait. Log each network stage on UART0 at 115200 baud using fixed descriptions without identifiers, addresses or credentials. Keep the last error code in checked RTC state. Bound the entire radio session including scans, DHCP, DNS, discovery, retransmits and acknowledgements to 7 s. Allow one retry inside this deadline. Limit the cached association to 2.2 s. Stop work waits at 6.1 s and have an independent task request Wi-Fi stop by about 6.75 s, allowing time for teardown. The 7 s figure is a hardware acceptance target including driver latency. Count success only on `MQTT_EVENT_PUBLISHED` for the state packet ID. QoS 1 permits duplicates. Disconnect cleanly, stop Wi-Fi and sleep. Use a 10 s watchdog for the normal measurement/report path, separate from the gesture, USB and setup timers.

After consecutive failures the next scheduled attempts are 1, 2, 4, then 8 sample periods apart, capped at 8. Continue sampling every 900 s and replace the pending sample in RTC memory. Publish only the freshest sample on reconnection. Reset backoff on state PUBACK. Do not write an outage queue to flash.

An unexpected reset counts toward that same failure history. Pause battery requests until the next sample deadline plus the remaining skipped periods (15, 30, 60 or 120 minutes from the fault). Sampling continues through skipped periods when power permits. The first eligible scheduled slot ends the pause even if radio use is inhibited. If a manual report on USB finishes sooner, it ends the pause whether it succeeds or fails. Success clears backoff and failure advances it. Opening setup alone leaves the pause in force. A fresh fault starts another pause.

D1 is red. Solid on USB means STAT is sinking current during charging. Off on USB means inactive and cannot prove a full or even connected pack. On battery use 50 ms flashes with 150 ms gaps. Give one for acknowledgement. Give two for failure, an unconfigured tap or a tap or hold blocked by the fault pause. A low cell takes priority with three flashes. A skipped network attempt alone gives no flashes. Give the low warning on inhibited low-cell checks, once if a blocked press coincides with the check. Stay dark below 3300 mV and on invalid BAT. A missing setup key or AP start failure gives two flashes. In setup flash for 50 ms every 2 s on battery only. Stop flashes during captures.

The model uses assumed **whole-board** current by phase. The [module current tables](https://documentation.espressif.com/esp32-c3-wroom-02_datasheet_en.pdf#page=24) give 82 mA RX, up to 345 mA TX in the listed Wi-Fi modes and 5 µA typical deep sleep. TX time below is an equivalent high-current allowance removed from the other radio times.

The [board budget](DESIGN.md) assumes 700 mAh usable from a nominal 1000 mAh pack and uses the timing below. Allow 0.80 s for wake and sensing. At least 0.32 s for cable qualification, 0.014 s between the first and last BAT samples and 0.22 s for light are sequential. Air and probe overlap light. The remaining 0.246 s allows for boot, peripheral setup, I/O and scheduling. Bootloader logging is off and image validation is skipped on deep-sleep wakes only. Remove the former 1 s DHCP probe from the normal network budget. These times are assumptions for hardware, independent of the Ethernet emulator.

| Normal local report | s | mA | mA·s |
|---|---:|---:|---:|
| Boot, USB qualification, light, air and probe | 0.80 | 35 | 28 |
| Cached association and IP | 0.60 | 100 | 60 |
| DNS, TCP and MQTT login | 0.40 | 100 | 40 |
| Publish wait, PUBACK and teardown | 0.25 | 100 | 25 |
| Aggregate transmit bursts | 0.10 | 345 | 34.5 |
| Feedback and sleep entry | 0.05 | 30 | 1.5 |
| Total | 2.20 | | 189 |

Normal active charge is 0.0525 mAh or 0.70 J at 3.7 V. Conservatively count 60 µA throughout each 900 s cycle, adding 54 mA·s. Mean mA = 0.060 + active mA·s / 900. Days = 700 / (24 × mean mA).

| Scenario | Active mA·s per scheduled cycle | Mean µA | Days |
|---|---:|---:|---:|
| Normal | 189 | 270 | 108.0 |
| Weak signal, successful | 28 + 6.05 × 100 + 0.35 × 345 + 1.5 = 755.25 | 899 | 32.4 |
| Router down, steady backoff | 28 + (7 × 100 + 0.25 × 30) / 8 = 116.44 | 189 | 154.0 |

Weak reception assumes 6.40 s of radio use, including 0.35 s of equivalent transmit time. A missing router means seven seconds at a blended 100 mA plus two failure flashes, once per eight slots after backoff. Sensing continues each slot. Attempts at slots 0, 1, 3 and 7 cost about 0.59 mAh extra over the steady rate in the first eight slots. The longer outage estimate delivers no reports.

Assume one light range, negligible extra time for daily discovery, no setup, manual wakes or USB and no additional resets. Two extra ranges cost about 15.4 mA·s. Each extra second at 100 mA per cycle adds 111 µA. A 60-day target allows 383.5 mA·s active per cycle. Verify on the bench before promising battery life.

## First flash and updates

Use a charged pack. With USB disconnected and the board unpowered, **hold WAKE while plugging in the cell**. Release after power settles, then attach a USB-C data cable. Alternatively, with power present hold WAKE, briefly ground EN (TP1) to TP4, release EN and wait at least 3 ms before releasing WAKE. Use the [USB Serial/JTAG ROM port](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32c3/api-guides/usb-serial-jtag-console.html) and run `python provision.py PORT` in the firmware directory before the first load. Follow the build and load instructions in the firmware package. The merged first-load image starts at address 0 and fills the gap over settings with erased bytes. For the same layout, the application-only image goes at 0x10000 and preserves settings. Both images leave identity untouched. The installer checks the entire identity partition by readback before revealing the password. Reset with WAKE released to run. Update over USB with the same ROM procedure and preserve NVS. UART recovery uses crossed TX/RX with common ground and the same boot straps. No OTA service is specified.
