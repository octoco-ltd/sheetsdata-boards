# CO₂ light · six checks before the first build

29 December 2026 · [Air dial rev 0.6](../co2-light/) · ESP32-C6 and SCD41

With a 13 ms delay on the simulated I²C bus, the firmware let the radio send too early. It counted the 500 ms wait from the start of the loop, before it sent the sensor's stop command. With the radio and sensor both busy, the power model put the buck input at **3.74 V**. Its operating range starts at **4.0 V**.

The timer now starts when the I²C transfer finishes. The remaining question for the first board is whether background Wi-Fi packets still pull the rail down. No board, probe or printed case was available.

![KiCad render of the underside with the sensor island in the middle, USB at the top and the antenna at the bottom](img/board.png)

The prompts below are the actual tool inputs and commands. The servers take structured arguments. Paths are shortened to the relevant project folder, session IDs are placeholders, and repeated calls with identical arguments are shown once. Screenshots show local reports formatted from the returned data. The waveforms come from the simulator's raw samples.

## 1. Parts and datasheets

**Tool** · SheetsData MCP. An anonymous session could read the sensor data but got HTTP 401 for the other lookups. The connected MCP returned the datasheet, comparison and design-fit results. Both connected `find_alternative` calls failed. An anonymous JSON-RPC retry also returned HTTP 401. Tests requiring `SHEETSDATA_API_KEY` were skipped.

**Prompt**

```text
read_datasheet(part_number="SCD41-D-R2", mode="search", query="peak current supply ripple 3.3 V")
read_datasheet(part_number="SCD41-D-R2", mode="search", query="stop_periodic_measurement execution time")
read_datasheet(part_number="TPS7A2033PDBVR", section="electrical")
read_datasheet(part_number="TPS7A2033PDBVR", section="pinout")
read_datasheet(part_number="TPS7A2033PDBVR", mode="search", query="recommended operating conditions output capacitor")
compare_parts(part_numbers=["TPS7A2033PDBVR","LP5907MFX-3.3/NOPB"])
check_design_fit(part_number="TPS7A2033PDBVR", input_voltage=5, output_voltage=3.3, output_current=0.207)
find_alternative(part_number="TPS7A2033PDBVR", constraints=["same_package","drop_in"], limit=3)
read_datasheet(part_number="LP5907MFX-3.3/NOPB", mode="search", query="output capacitance maximum recommended operating conditions")
```

**Returned, trimmed** · SCD4x table 4, p.4 gives a 205 mA peak at 3.3 V and a 30 mV peak-to-peak unloaded ripple limit. The stop command `0x3f86` takes up to 500 ms (pp.8, 10). With both 5.1 kΩ pull-ups low, add about 1.3 mA. Rounding up to 207 mA gave **PASS** against a 240 mA derated limit for U4. This screens ratings only. Measure ripple at TP8.

The comparison flagged a summary for the DQN package. The DBV row in TPS7A20 §5.5 gives 145 mV maximum dropout at 300 mA, measured at 95% of nominal output. The automated check used 140 mV. For the DBV part, the ±1.5% regulation specification requires at least 3.6 V at the input. We checked the proposed LP5907 directly against its datasheet. We could not verify a drop-in replacement.

**Change** · Keep TPS7A2033PDBVR. Its 1–200 µF range (p.5) covers the nominal 20.1 µF load. The [parts list](../co2-light/hardware/parts-and-alternatives.csv) suggested leaving off C12 for the LP5907. That still leaves 10 µF at C10 and 100 nF at C11, above 10 µF nominal. The actual value depends on bias, temperature and tolerance. Check effective capacitance and equivalent series resistance before substitution (LP5907 p.6). We updated the [sensor sheet](../co2-light/hardware/sensor.kicad_sch) and [rules P7–P10](../co2-light/hardware/NOTES.md#1-supply).

![Supply check and U4 pin 5 net trace](img/rail.png)

## 2. Schematic and PCB

**Tool** · [Seeed Studio KiCad MCP](https://github.com/Seeed-Studio/kicad-mcp-server/tree/8058cc6f137f8fc0633ae68af35409f7f22595de). KiCad CLI 9.0.2 reported "Failed to load schematic" for ERC and "Failed to load board" for DRC. The board header is KiCad 10, format 20260206. Used 10.0.9 for the project, with the repository's own libraries.

**Prompt** · From [hardware](../co2-light/hardware/), with `KICAD_CLI` pointing at 10.0.9.

```text
run_erc(schematic_path="air-dial.kicad_sch")
run_drc(pcb_path="air-dial.kicad_pcb")
run_drc(pcb_path="air-dial-panel.kicad_pcb")
get_pcb_statistics(file_path="air-dial.kicad_pcb")
kicad-cli sch export netlist --format kicadxml air-dial.kicad_sch -o current.xml
trace_netlist_connection(netlist_path="current.xml", reference="U4", pin_number="5")
render_pcb(pcb_path="air-dial.kicad_pcb", side="bottom", width=1500, height=1500, quality="high", rotate="-25,0,20", output_path="mcpfull.png")
kicad-cli sch erc --exit-code-violations -o final-erc.rpt air-dial.kicad_sch
kicad-cli pcb drc --refill-zones --schematic-parity --exit-code-violations -o final-board.rpt air-dial.kicad_pcb
kicad-cli pcb drc --refill-zones --exit-code-violations -o final-frame.rpt air-dial-panel.kicad_pcb
```

**Returned, trimmed** · Four copper layers, 120 footprints, 472 track segments and 282 vias. U4.5 reaches both sensor supply pins, R13, R14, C10, C11, C12 and TP8. Comparing KiCad XML before and after the sheet edits gave identical pin membership for all 90 net entries, including unconnected pins.

| Check | Active errors or warnings | Unconnected pads | Exclusions |
|---|---:|---:|---|
| [ERC](../co2-light/hardware/reports/erc.rpt) | 0 | — | Existing ignored checks listed in report |
| [Board DRC](../co2-light/hardware/reports/drc-board.rpt) | 0 | 0 | 8, H1–H4 only |
| [Frame DRC](../co2-light/hardware/reports/drc-frame.rpt) | 0 | 0 | 8, H1–H4 only |

**Change** · Retained the dispatch branch's KiCad repair from `a9fb9a9`. J1's locating holes sit 0.194 mm from its own ground pads. The [0.19 mm rule](../co2-light/hardware/air-dial.kicad_dru) applies only within J1. Each mounting hole and its own footprint lie inside that post's keepout. Both projects exclude those pairs individually. The keepouts remain. Repeating DRC with `--severity-all` listed exactly those eight per project. Board-to-schematic parity had zero issues. Updated the power and sensor sheet annotations to reflect the simulation results and limits below. No copper moved.

[![Power sheet with the plug-in damper, input switch, reservoir and buck converter](img/power.png)](img/power.png)

## 3. Review

**Skill** · [kicad-happy](https://github.com/aklofas/kicad-happy/tree/84dd153ff6bb4f9489d8d2d1876bdc94b338bda1/skills/kicad), including the EMC and offline SPICE checks.

**Prompt** · `S` is the KiCad skill's scripts folder, `K` its parent and `H` the hardware folder.

```sh
python "$S/analyze_schematic.py" "$H/air-dial.kicad_sch" --output sch.json
python "$S/analyze_pcb.py" "$H/air-dial.kicad_pcb" --full --schematic sch.json --output pcb.json
python "$S/cross_analysis.py" --schematic sch.json --pcb pcb.json --output cross_analysis.json
python "$S/analyze_thermal.py" --schematic sch.json --pcb pcb.json --output analyze_thermal.json
python "$K/../emc/scripts/analyze_emc.py" --schematic sch.json --pcb pcb.json --output analyze_emc.json
python "$K/../spice/scripts/simulate_subcircuits.py" sch.json --offline --output benches.json --simulator ngspice
```

**Returned, trimmed** · The feedback detector reported U3 at 3.327 V with a *heuristic* 0.8 V reference. The exported FB net connects U3.3, R7.2 and R8.1. The fitted 69.8 kΩ and 22.1 kΩ give that voltage using LMR54410 p.5. U5 and U8 were classified as LDOs. They are TPS2553 current-limited switches.

The cross-check flagged four unprotected pins at J1. A8 and B8 are unused SBU pins. A5 and B5 go only to R3 and R4. U7 protects the data lines. **CC1 and CC2 have no dedicated clamps.** The VBUS warning missed F1 between J1 and C7/C43. The panel carries the fiducials flagged as missing on the bare board. H1–H4 explain four keepout flags. The edge warnings use footprint extents. For example, the end LEDs' reported 0.03 mm is different from the [0.55 mm pad clearance](../co2-light/hardware/calc/geometry.txt).

**Change** · Added CC-pin ESD testing and review of the 0.10 mm via annuli under U1 to [first-board checks](../co2-light/hardware/NOTES.md#to-measure-on-the-first-board). Leave the sensor island thermally isolated. Adding the suggested thermal vias could conduct board heat to U2.

**Review limits** · The thermal estimate of 62 °C at U3 and 19 EMC findings, including return-path and switch-harmonic warnings, are screening results. The generic subcircuits gave 10 passes and five informational results. No standalone crystal to check. The project supplied no local datasheet cache, Gerbers or previous analyzer results. The analyzer skipped 18 blank part-number pairs. The selected MCP lookups cover the power decisions. A lifecycle audit and a check of every pin remain open. Keep fabrication tolerances, ESD and EMC open for hardware review.

![kicad-happy connector warning, KiCad pin trace and U3 divider](img/review.png)

## 4. Simulation

**Tool** · [SPICEBridge](https://github.com/clanker-lover/spicebridge/tree/fb1de30fda06f28e04def71594b44d4ef4e79b91) with ngspice 44.2. TP9 is the input of current limiter U8. TP10 is on the other side, at the input of buck converter U3.

**Prompt** · Each call used one of the circuit descriptions below. `id` is the ID returned by `create_circuit`. The two circuits both call the test point `out`.

```text
create_circuit(netlist=plug)
run_transient(circuit_id=id, step_time=1e-9, stop_time=60e-6)
delete_circuit(circuit_id=id)
create_circuit(netlist=burst)
run_transient(circuit_id=id, step_time=1e-6, stop_time=0.44)
delete_circuit(circuit_id=id)
```

<details>
<summary>SPICE inputs and sweep values</summary>

The fixed-capacitance `plug` input used cable pairs of (1 µH, 0.15 Ω), (2 µH, 0.15 Ω) and (2 µH, 0.05 Ω). On the last cable we also swept C56, the sum of C5 and C6, through 4.4, 3.96, 3.1, 2.2, 1.55, 1.1 and 0.88 µF.

```spice
CO2 light - cable and fuse to U8
Vplug in 0 PULSE(0 5.5 0 1n 1n 100u 200u)
Lcable in line 2u
Rcable line raw 0.05
Rfuse raw out 0.09
Cdirect out 0 200n
R1 out damp 1
C56 damp 0 3.1u
.end
```

For the voltage-dependent runs we replaced the C56 line with the following charge model. We estimated the relative capacitance at 1 V intervals from 0 to 7 V on the typical DC bias plot (Murata GRM188R61E225KA12D, p.2). We integrated the piecewise linear curve to get charge.

```spice
C56 damp 0 Q='4.4u*(v(damp)+0.0100*max(v(damp)-0,0)^2-0.0450*max(v(damp)-1,0)^2-0.0300*max(v(damp)-2,0)^2-0.0100*max(v(damp)-3,0)^2-0.0000*max(v(damp)-4,0)^2+0.0250*max(v(damp)-5,0)^2+0.0100*max(v(damp)-6,0)^2+0.0400*max(v(damp)-7,0)^2)'
```

The pairs of nominal capacitance in µF and R1 in Ω were (4.4, 1), (3.96, 0.99), (3.96, 1.01), (2.2, 1) and (1.98, 1).

The `burst` input used (Vport, Isens) pairs of (4.5 V, 205 mA), (4.75 V, 205 mA) and (4.5 V, 18 mA).

```spice
CO2 light - U8 limited input to U3 during TX
Vport port 0 4.5
Bu8 port out I=min(0.3512,max(0,(v(port)-v(out))/0.425))
Crail out 0 17.8u
R19 out vr 150
Bd22 vr out I=max(0,(v(vr)-v(out)-0.26)/0.4)
C42 vr 0 264u
Bu5 out led I=min(0.110,(v(out)-v(led))/0.135)
Cled led 0 88u
Iled led 0 PULSE(10.5m 180.5m 1m 10n 10n 232.35u 1m)
Isens out 0 205m
Vradio load 0 PULSE(82m 251m 1m 10n 10n 500u 20m)
Bu3 out 0 I=v(load)*3.3/0.88/max(v(out),2.6)
.end
```

</details>

**Returned, trimmed** · ngspice printed its banner and batch messages on the MCP output stream. The client flagged those lines as invalid JSON-RPC. All 18 runs still returned results. We checked the end time and matched the peak of `v(out)` against the raw samples for each run. For radio bursts we took the minimum from those samples because the summary only reports the peak.

| Test | Simulated result | What to check |
|---|---:|---|
| TP9, 5.5 V step, 2 µH and 0.05 Ω cable, fixed 3.1 µF | 6.52 V peak | Compare with the [fixed-capacitance calculation](../co2-light/hardware/calc/power.txt) |
| Same cable, typical bias curve, C5 and C6 fitted | 6.60 V peak | U8 absolute maximum is 7 V (TPS2553 p.5) |
| Same curve, either C5 or C6 missing | 7.87 V peak | Exceeds the absolute maximum |
| TP10, 4.50 V port, 205 mA sensor load | 3.74 V minimum | Below U3's 4.0 V operating minimum (LMR54410 p.4) |
| TP10, 4.75 V port, 205 mA sensor load | 4.04 V minimum | Only 40 mV to spare |
| TP10, 4.50 V port, 18 mA sensor load | 4.35 V minimum | Comparison at the sensor's average load |

![TP9 plug-in overshoot and the last TP10 voltage dip during a radio burst](img/transients.png)

The radio draws 251 mA at 3.3 V for 0.5 ms every 20 ms in this model. We held the sensor load constant for 440 ms, a stress window estimated from the average current. We assumed 88% buck efficiency, 264 µF at C42 and the minimum U8 current limit of 351.2 mA. These simplified loads cannot predict whether the board resets. The 18 mA case uses the sensor's average current. We have no measurement of the stopped sensor.

**Change** · The [power calculation](../co2-light/hardware/calc/power.py) used to call 3.74 V a pass. It now checks both ports against the operating minimum. We updated the [power sheet](../co2-light/hardware/power.kicad_sch), parts list and rules P12, P14, P15 and P17. Inspect R1, C5 and C6 before applying power. Measure TP9 on plug-in and capture TP10 with Wi-Fi connected while the sensor measures.

## 5. Enclosure

**Tool** · [OpenSCAD MCP](https://github.com/RobertCoop/openscad-mcp/tree/bde0b238c29c45408fef6f54aae7a1a14d5b64ee) with OpenSCAD 2021.01. The `feat/hardware-agent-skills` branch of `octoco-ltd/hardware-agent-skills` contained only `README.md` at `062e2c3`. The casing, enclosure and industrial design skills were unavailable.

**Prompt** · Paths are relative to the [case folder](../co2-light/case/). The first four rays start under the feet. The last two start under the flat base and the central vent.

```text
measure(mode="probe", scad_content='import("base.stl");', rays=[[26.5,0,-1,0,0,1],[0,26.5,-1,0,0,1],[-26.5,0,-1,0,0,1],[0,-26.5,-1,0,0,1],[15,0,-1,0,0,1],[0,0,-1,0,0,1]])
measure(mesh="base.stl")
render(scad_file="assembly.scad", variables={"separation":16}, image_size=[1300,1440], color_scheme="Tomorrow", views=["isometric"])
render(scad_file="assembly.scad", image_size=[1300,1000], color_scheme="Tomorrow", views=["bottom","isometric"])
render(scad_file="assembly.scad", mode="section", section_axis="y", section_offset=0, image_size=[1450,680], color_scheme="Tomorrow")
openscad -o case.csg assembly.scad
openscad -o case-bad.csg -D 'foot_height=3.0' assembly.scad
```

**Returned, trimmed** · The base is a closed mesh with no open edges. The four pockets start at z = 0.4 mm. The flat base starts at z = 0 and the centre ray passes through the vent. A 3.4 mm foot leaves exactly **3.0 mm** under the base. Compression reduces that gap. All views and the section rendered without warnings.

**Change** · Added [assembly.scad](../co2-light/case/assembly.scad) to place the four print meshes in the STEP assembly coordinates. It shows reference feet and omits the PCB and screws. The default height passes. Setting it to 3.0 mm triggers the clearance assertion because only 2.6 mm remains. The [assembly instructions](../co2-light/case/README.md) now call for a check under load. The print meshes are unchanged.

| Exploded assembly | Feet and sensor vents |
|---|---|
| ![Lid, body, light ring and base separated by height](img/stack.png) | ![Four feet around the open sensor vents](img/feet.png) |

![Section through the centre of the assembled enclosure at y = 0](img/section.png)

Check the lid return and the vent gap on a print. The [existing fit report](../co2-light/hardware/reports/case-fit.txt) gives only 0.10 mm between the lid finger and the switch at rest.

## 6. Firmware and bench

**Tools** · [PlatformIO MCP](https://github.com/jl-codes/platformio-mcp/tree/297fcb0f77eff435c6501b9c9e7733e032b84220) and [embedded-debugger-mcp](https://github.com/Adancurusul/embedded-debugger-mcp/tree/b6d4d8b3c35178104c2e45a7a180cca1f8adf81a). Used the project's ESP-IDF build and host tests for the ESP32-C6.

**Prompt** · `F` is the [firmware folder](../co2-light/firmware/). Run the shell commands there with ESP-IDF v5.5.7 active.

```text
list_devices()
check_project(projectDir=F, background=false)
build_project(projectDir=F, background=false)
list_probes()
```

```sh
test/run.sh
idf.py fullclean
idf.py build
idf.py size size-components size-files
```

For static analysis we replayed the five application C commands from `build/compile_commands.json` with `-fanalyzer` and a temporary output object. The build already sets `-Wall -Wextra -Werror` for those files.

**Returned, trimmed** · PlatformIO saw only a generic serial port. Both project calls returned `NotPlatformIOProjectError` because the project has no `platformio.ini`. The debugger found no probes. No flash, hardware trace or physical measurement was possible.

Adding 13 ms of delay to the simulated stop exposed **6,419 failed checks** with the original timer. The test samples the radio every millisecond, so multiple failures can belong to a single transmission.

**Change** · [main.c](../co2-light/firmware/main/main.c) now records the time after the stop command completes on I²C. It blocks new senders before checking for radio users, so a request cannot slip in as measurement restarts. If the stop fails, the firmware switches off the sensor supply. [logic.c](../co2-light/firmware/main/logic.c) waits past the 500 ms tick because the clock rounds down. The [tests](../co2-light/firmware/test/) cover both the delayed transfer and the boundary across clock wrap.

![Host test failure before the fix, passing results after it, ESP-IDF sizes and probe status](img/firmware.png)

The host run passed 224,253 logic checks and 1,938,904 main-loop checks with address and undefined-behaviour sanitizers. The simulated two-hour run served 1,780 replies and took 907 readings. GCC reported no findings in the five C files. The [build report](../co2-light/firmware/build-report.txt) records an 877,328-byte image, 58% free in the app partition and a CMake policy warning for the bootloader.

**First board** · Trigger on the end of the SCD41 stop command (`0x3f86`). Check for at least 500 ms before the application starts sending. Watch TP8 for sensor supply ripple and TP10 for dips below 4.0 V, including during background Wi-Fi traffic. The host tests cannot exercise the radio driver or prove the power margin.
