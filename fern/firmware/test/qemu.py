"""Run the release image with external inputs for QEMU's missing C3 peripherals."""
from pathlib import Path
import os
import re
import subprocess
import sys
import tempfile
import time

build = Path(sys.argv[1]).resolve()
mode = sys.argv[2:]
assert mode in ([], ["--invalid-battery"], ["--fault"], ["--transient"], ["--low-battery"])
invalid = mode == ["--invalid-battery"]
low = mode == ["--low-battery"]
fault = mode == ["--fault"]
transient = mode == ["--transient"]
print("Case:", mode[0] if mode else "missing sensors")
elf = build / "fern.elf"
image = Path(__file__).resolve().parents[1] / "release/fern-esp32c3.bin"
dis = subprocess.check_output(["riscv32-esp-elf-objdump", "-d", elf], text=True)


def after_load(function, operand):
    code = dis.split(f"<{function}>:\n")[1].split("\n\n")[0]
    return re.search(r"\blw\s+a5," + re.escape(operand) + r"\n([0-9a-f]+):", code)[1]


inputs = [
    (after_load("gpio_get_level", "60(a5)"), 0xF0),
    (after_load("adc_oneshot_hal_convert", "68(s0)"), 0x80000000),
    (after_load("adc_oneshot_hal_convert", "44(s0)"), 4095 if invalid else 2200 if low else 2850),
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
                                  "-x", "commands", elf], cwd=work, timeout=60, text=True,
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
    if fault:
        assert "unexpected reset" in uart and "timer 900000 ms, GPIO mask 0x10" in uart
        assert "settings" not in uart and "network attempt" not in uart
        assert "RTC failure count 1" in gdb.stdout
    elif low:
        assert "ADC loads 32" in gdb.stdout
        assert "empty battery" in uart and "timer 0 ms, GPIO mask 0x20" in uart
        assert "light unavailable" not in uart and "air unavailable" not in uart
    elif invalid:
        assert "ADC loads 4" in gdb.stdout
        assert "invalid battery" in uart and "timer 10800000 ms, GPIO mask 0x20" in uart
        assert "light unavailable" not in uart and "air unavailable" not in uart
    else:
        assert "light unavailable" in uart
        assert "air unavailable" not in uart  # a cold start leaves the air sensor alone
        assert "GPIO mask 0x30" in uart
    if transient:
        assert "ADC loads 50" in gdb.stdout and "BAT 3868 mV" in uart
    for expected in (("deep sleep",) if fault else ("no valid settings", "deep sleep")):
        assert expected in uart, expected
    assert not re.search("panic|watchdog|wdt|rebooting", uart, re.I)
