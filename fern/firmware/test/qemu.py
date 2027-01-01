"""Run the release image with external inputs for QEMU's missing C3 peripherals."""
from pathlib import Path
import json
import os
import re
import subprocess
import sys
import tempfile
import time

build = Path(sys.argv[1]).resolve()
mode = sys.argv[2:]
# ADC reading for every pin, level of GPIO0 to 7, seconds that the run may take.
# 2905 stands for 3.85 V on the cell. 3349 is an empty 2.5 V cell on revision B, which halves it.
# That is the lowest voltage there and comes closest to a valid reading.
cases = {"": (2905, 0xF0, 60), "--transient": (2905, 0xF0, 60), "--fault": (2905, 0xF0, 60),
         "--low-battery": (2264, 0xF0, 60), "--invalid-battery": (4095, 0xF0, 60),
         "--revision-b": (3349, 0xF0, 60), "--usb": (2905, 0xD0, 240), "--hold": (2905, 0xE0, 120)}
assert len(mode) < 2 and "".join(mode) in cases
sample, pins, limit = cases["".join(mode)]
invalid = mode in (["--invalid-battery"], ["--revision-b"])
low = mode == ["--low-battery"]
fault = mode == ["--fault"]
transient = mode == ["--transient"]
print("Case:", mode[0] if mode else "missing sensors")
elf = build / "fern.elf"
image = Path(__file__).resolve().parents[1] / "release/fern-esp32c3.bin"
config = json.loads((build / "config/sdkconfig.json").read_text())
# A hung or browned-out Fern must reset, and nothing may pull at the pins while it sleeps.
for option, value in {"ESP_BROWNOUT_DET": True, "ESP_TASK_WDT_PANIC": True, "ESP_TASK_WDT_TIMEOUT_S": 10,
                      "ESP_SLEEP_GPIO_ENABLE_INTERNAL_RESISTORS": False}.items():
    assert config.get(option, False) == value, option
dis = subprocess.check_output(["riscv32-esp-elf-objdump", "-d", elf], text=True)


def after_load(function, operand):
    code = dis.split(f"<{function}>:\n")[1].split("\n\n")[0]
    return re.search(r"\blw\s+a5," + re.escape(operand) + r"\n([0-9a-f]+):", code)[1]


inputs = [
    (after_load("gpio_get_level", "60(a5)"), pins),
    (after_load("adc_oneshot_hal_convert", "68(s0)"), 0x80000000),
    (after_load("adc_oneshot_hal_convert", "44(s0)"), sample),
]
sleep = dis.split("<rtc_deep_sleep_start>:\n")[1].split("\n\n")[0]
crc = re.search(r"lw\s+t0,0\(a2\)\n([0-9a-f]+):", sleep)[1]
stop = re.search(r"sw\s+t0,0\(a4\)\n([0-9a-f]+):", sleep)[1]
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    for line in (build / "flash_args").read_text().splitlines()[1:]:
        offset, path = line.split()
        assert image.read_bytes().startswith((build / path).read_bytes(), int(offset, 16))
    flash = image.read_bytes().ljust(4194304, b"\xff")
    (work / "flash.bin").write_bytes(flash)
    efuse = bytearray(1024)
    efuse[38] = 12
    efuse[64] = 1
    (work / "efuse.bin").write_bytes(efuse)
    commands = "set confirm off\nset pagination off\n"
    if "IDF_PATH" in os.environ:
        src = Path(os.environ["IDF_PATH"]) / "components/esp_hw_support"
        commands += f"set substitute-path /COMPONENT_ESP_HW_SUPPORT_DIR {src}\n"
        commands += f"set substitute-path /COMPONENT_ESP_SYSTEM_DIR {src.parent / 'esp_system'}\n"
    commands += f"set substitute-path /COMPONENT_MAIN_DIR {image.parents[1] / 'main'}\n"
    commands += "target remote ./fern.sock\n"
    if fault:
        print("Override esp_reset_reason after app_main entry with ESP_RST_WDT.")
        commands += ("tbreak app_main\ncontinue\ntbreak esp_reset_reason\ncontinue\n"
                     "return (esp_reset_reason_t)7\n")  # ESP_RST_WDT
    if transient:
        print("Override ADC load 2 with saturation (4095) for one acquisition.")
    commands += ("break adc_oneshot_config_channel\ncommands\nsilent\n"
                 "printf \"ADC channel %d attenuation %d\\n\", channel, config->atten\ncontinue\nend\n")
    commands += "set $samples=0\n"
    for pc, value in inputs:
        print(f"External input after MMIO load at 0x{pc}: a5 = {value:#x}", flush=True)
        commands += f"break *0x{pc}\ncommands\nsilent\nset $a5={value}\n"
        if pc == inputs[-1][0]:
            commands += "set $samples=$samples+1\n"
            if transient:
                commands += "if $samples==2\nset $a5=4095\nend\n"
        commands += "continue\nend\n"
    print(f"Supply RTC memory CRC completion bit at 0x{crc}; stop after SLEEP_EN at 0x{stop}.")
    commands += f"break *0x{crc}\ncommands\nsilent\nset $t0=0x80000000\ncontinue\nend\n"
    commands += f"break *0x{stop}\ncontinue\ninfo registers pc a4 t0\nprintf \"ADC loads %d\\n\", $samples\n"
    if fault:
        commands += "printf \"RTC failure count %u\\n\", 'main.c'::rtc.cycle.failures\n"
    commands += "disconnect\n"
    (work / "commands").write_text(commands)
    cmd = ["qemu-system-riscv32", "-M", "esp32c3", "-nographic", "-no-reboot", "-nic", "none",
           "-drive", "file=flash.bin,if=mtd,format=raw",
           "-drive", "file=efuse.bin,if=none,format=raw,id=efuse",
           "-global", "driver=nvram.esp32c3.efuse,property=drive,value=efuse",
           "-S", "-chardev", "socket,id=debug,path=fern.sock,server=on,wait=off",
           "-gdb", "chardev:debug"]
    with (work / "uart").open("wb") as log:
        p = subprocess.Popen(cmd, cwd=work, stdin=subprocess.DEVNULL, stdout=log, stderr=log)
        try:
            time.sleep(.5)
            gdb = subprocess.run(["riscv32-esp-elf-gdb-no-python", "-nx", "-batch",
                                  "-x", "commands", elf], cwd=work, timeout=limit, text=True,
                                 restore_signals=False,
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            print(gdb.stdout)
            print("Debugger exit status", gdb.returncode)
        finally:
            p.terminate()
            p.wait()
            uart = (work / "uart").read_text(errors="replace")
            print(uart)
    assert gdb.returncode == 0 and "rtc_deep_sleep_start" in gdb.stdout
    assert uart.count("ESP-ROM:") == 1
    assert re.search(rf"pc\s+0x{stop}", gdb.stdout)
    assert re.search(r"a4\s+0x60008018", gdb.stdout)
    assert re.search(r"t0\s+0x[89a-f]", gdb.stdout)
    # 12 dB for the probe, 6 dB for the cell.
    assert "ADC channel 0 attenuation 3\nADC channel 3 attenuation 2\n" in gdb.stdout
    if fault:
        assert "unexpected reset" in uart and "timer 900000 ms, GPIO mask 0x10" in uart
        assert "settings" not in uart and "network attempt" not in uart
        assert "RTC failure count 1" in gdb.stdout
    elif low:
        assert "ADC loads 32" in gdb.stdout
        assert "empty battery" in uart and "timer 0 ms, GPIO mask 0x20" in uart
        assert "light unavailable" not in uart and "air unavailable" not in uart
    elif invalid:
        assert f"ADC loads {4 if sample == 4095 else 32}\n" in gdb.stdout
        assert "invalid battery" in uart and "timer 10800000 ms, GPIO mask 0x20" in uart
        assert "light unavailable" not in uart and "air unavailable" not in uart
    else:
        assert "light unavailable" in uart
        assert "air unavailable" not in uart  # a cold start leaves the air sensor alone
        if mode == ["--usb"]:  # a minute of USB with a battery check every five seconds
            assert uart.count("BAT 3845 mV, USB 1") == 2 and re.search(
                "ADC loads (240|256)\n", gdb.stdout)  # 11 checks, or 12 if the last one is just in time
            assert "timer 60000 ms, GPIO mask 0x10" in uart
        elif mode == ["--hold"]:  # no setup password is stored here, so setup stays closed
            assert "Setup could not start" in uart and "timer 30000 ms, GPIO mask 0x20" in uart
        else:
            assert "timer 900000 ms, GPIO mask 0x30" in uart
    if transient:
        assert "ADC loads 50" in gdb.stdout and "BAT 3845 mV" in uart
    for expected in (("deep sleep",) if fault else ("no valid settings", "deep sleep")):
        assert expected in uart, expected
    assert not re.search("panic|watchdog|wdt|rebooting", uart, re.I)
