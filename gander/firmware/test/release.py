"""Smoke-test the unmodified merged image and its matching release ELF in Espressif QEMU."""
from pathlib import Path
import json
import re
import subprocess
import sys
import tempfile
import time

out = Path(sys.argv[1]).resolve()
release = Path(sys.argv[2]).resolve() if len(sys.argv)>2 else Path(__file__).resolve().parents[1] / "release"
image = (release / "gander-esp32s3.bin").read_bytes()
config = json.loads((out / "config/sdkconfig.json").read_text())
assert config['LWIP_MAX_SOCKETS']==16 and not config['USJ_ENABLE_USB_SERIAL_JTAG']
assert config['APP_REPRODUCIBLE_BUILD']
assert b'"Nov 14 2023" "22:13:20"' in image  # UTC, SOURCE_DATE_EPOCH=1700000000
assert image[65536:] == (release / "gander-esp32s3-app.bin").read_bytes()
assert image[65536:] == (out / "gander.bin").read_bytes()
assert image[32768:35840] == (out / "partition_table/partition-table.bin").read_bytes()
for pattern in (b'!crash', b'!entry', b'RADIO fake', b'10.0.2.2'):
    assert pattern not in image

elf = out / "gander.elf"
dis = subprocess.check_output(["xtensa-esp32s3-elf-objdump", "-d",
                               "--disassemble=adc_oneshot_hal_convert", elf], text=True)
done = re.search(r"l32i\.n\s+a2, a7, 12\n([0-9a-f]+):\s+\w+\s+extui\s+a2, a2, 16, 1", dis)[1]
raw = re.search(r"l32i\.n\s+a8, a7, 12\n([0-9a-f]+):\s+\w+\s+memw", dis)[1]
print("Release flash. Emulate ADC eFuse V1, ADC completion and saturated input. No I2C devices.")
print("ADC completion at", done, "and data at", raw)
commands = f"""set confirm off
set pagination off
set substitute-path /COMPONENT_MAIN_DIR {release.parent / "main"}
target remote ./gander.sock
tbreak app_main
continue
set $conversions = 0
break *0x{done}
commands
silent
set $a2=65536
continue
end
break *0x{raw}
commands
silent
set $a8=4095
set $conversions=$conversions+1
continue
end
set $count=0
set $min=9999
set $max=0
set $bad=0
break drive
commands
silent
set $t=(unsigned int)'main.c'::heartbeat
if $count==0
 set $first=$t
else
 set $dt=$t-$prev
 if $dt<$min
  set $min=$dt
 end
 if $dt>$max
  set $max=$dt
 end
 if $dt<15 || $dt>25
  set $bad=$bad+1
 end
 if !'main.c'::view.trouble || 'main.c'::view.ready || 'main.c'::view.bell || 'main.c'::view.gate || 'main.c'::view.light || 'main.c'::view.aux
  printf "Unexpected output at %u\\n", $t
  quit 2
 end
end
set $prev=$t
set $count=$count+1
if $count%500==1
 printf "guard %u at %u ms, ADC conversions %u, trouble=%d ready=%d bell=%d aux=%d gate=%d light=%d\\n",$count,$t,$conversions,'main.c'::view.trouble,'main.c'::view.ready,'main.c'::view.bell,'main.c'::view.aux,'main.c'::view.gate,'main.c'::view.light
end
if $t-$first<60020
 continue
end
end
continue
printf "elapsed=%u intervals=%u min=%u max=%u outside_15_25=%u\\n",$t-$first,$count-1,$min,$max,$bad
disconnect
"""
with tempfile.TemporaryDirectory() as folder:
    work = Path(folder)
    (work / "flash.bin").write_bytes(image.ljust(8388608,b"\xff"))
    efuse = bytearray(1024)
    efuse[64] = 1
    (work / "efuse.bin").write_bytes(efuse)
    (work / "script").write_text(commands)
    cmd = ["qemu-system-xtensa", "-M", "esp32s3", "-nographic", "-no-reboot",
           "-accel", "tcg,thread=single", "-icount", "shift=2,sleep=off", "-nic", "none",
           "-drive", "file=flash.bin,if=mtd,format=raw", "-drive", "file=efuse.bin,if=none,format=raw,id=efuse",
           "-global", "driver=nvram.esp32s3.efuse,property=drive,value=efuse", "-S",
           "-chardev", "socket,id=debug,path=gander.sock,server=on,wait=off", "-gdb", "chardev:debug"]
    with (work / "uart").open("wb") as stream:
        proc = subprocess.Popen(cmd, cwd=work, stdin=subprocess.DEVNULL, stdout=stream, stderr=stream)
        try:
            time.sleep(.6)
            if proc.poll() is None:
                result = subprocess.run(["xtensa-esp32s3-elf-gdb", "-nx", "-batch", "-x", "script", elf],
                                        cwd=work, timeout=1800, text=True, stdout=subprocess.PIPE,
                                        stderr=subprocess.STDOUT, restore_signals=False)
                print(result.stdout.replace(str(release.parent / "main"), "main"))
                assert result.returncode == 0
                elapsed, intervals, lo, hi, bad = map(int, re.search(r"elapsed=(\d+) intervals=(\d+) min=(\d+) max=(\d+) outside_15_25=(\d+)", result.stdout).groups())
                assert elapsed >= 60000 and 19.9 < elapsed/intervals < 20.1 and bad < 30
                assert "trouble=1 ready=0 bell=0 aux=0 gate=0 light=0" in result.stdout
            else:
                raise RuntimeError("QEMU exited before debugger attach")
        finally:
            if proc.poll() is None:
                proc.terminate()
            proc.wait()
            print((work / "uart").read_text(errors="replace"))

