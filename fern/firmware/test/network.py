"""With IDF, Espressif QEMU and localhost sockets: python test/network.py [scratch-dir]"""
import asyncio
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]


class RadioMismatch(AssertionError):
    """The guest completed a report cycle but violated its network contract."""


def build(work, port, mutation):
    app = work / "main"
    app.mkdir(parents=True, exist_ok=True)
    for name in ("CMakeLists.txt", "partitions.csv"):
        shutil.copy(root / name, work)
    for name in ("main.c", "fern.h", "network.c", "form.c", "rules.c", "rules.h", "messages.c"):
        shutil.copy(root / "main" / name, app)
    if mutation:
        before, after = mutation
        source = app / "network.c"
        original = source.read_text()
        assert original.count(before) == 1
        source.write_text(original.replace(before, after))
    shutil.copy(root / "test/ethernet.c", app)
    (app / "CMakeLists.txt").write_text(
        'idf_component_register(SRCS "main.c" "ethernet.c" "rules.c" "messages.c" "form.c"\n'
        '    PRIV_REQUIRES esp_eth esp_wifi esp_timer esp_netif esp_event lwip mqtt)\n'
        f'target_compile_definitions(${{COMPONENT_LIB}} PRIVATE TEST_PORT={port})\n')
    (work / "sdkconfig.defaults").write_text(
        (root / "sdkconfig.defaults").read_text() + "\nCONFIG_ETH_USE_OPENETH=y\n")
    os.environ.update(IDF_TARGET="esp32c3", CMAKE_BUILD_PARALLEL_LEVEL="2",
                      IDF_COMPONENT_MANAGER="0")
    for command in (["idf.py", "reconfigure"], ["cmake", "--build", "build", "--parallel", "2"]):
        subprocess.run(command, cwd=work, stdout=sys.stderr, check=True)
    out = work / "build"
    flash = bytearray(b"\xff" * 4194304)
    for line in (out / "flash_args").read_text().splitlines()[1:]:
        off, name = line.split()
        data = (out / name).read_bytes()
        flash[int(off, 0):int(off, 0)+len(data)] = data
    (work / "flash.bin").write_bytes(flash)
    efuse = bytearray(1024)
    efuse[38] = 12
    efuse[64] = 1
    (work / "efuse.bin").write_bytes(efuse)


async def packet(reader):
    read = reader.readexactly
    kind = (await read(1))[0]
    size = 0
    for shift in range(0, 28, 7):
        digit = (await read(1))[0]
        size |= (digit & 127) << shift
        if digit < 128:
            return kind, await read(size)
    raise ValueError("Invalid packet length")


async def run(work, only=None, mutation=None):
    async def broker(reader, writer):
        nonlocal attempts, clean
        try:
            kind, body = await packet(reader)
            assert kind == 16 and body.startswith(b"\0\4MQTT\4\xc2\0\x0f")
            assert re.fullmatch(rb"\0\x11fern-[0-9a-f]{12}\0\x04mock\0\x04test", body[10:])
            attempts += 1
            if case == "gone":
                return
            if case == "silent":
                await reader.read()
                return
            await asyncio.sleep(delay / 1000)
            writer.write(b"\x20\2\0" + (b"\5" if case == "refused" else b"\0"))
            if case == "refused":
                return
            while True:
                kind, body = await packet(reader)
                if kind == 224:
                    clean += 1
                    return
                assert kind == 0x33  # PUBLISH QoS 1, retained
                pos = 2 + int.from_bytes(body[:2], "big")
                records.append((body[2:pos].decode(), json.loads(body[pos+2:])))
                writer.write(b"\x40\2" + body[pos:pos+2])
        except Exception as exc:
            errors.append(exc)
        finally:
            writer.close()

    async with await asyncio.start_server(broker, "127.0.0.1", 0) as server:
        build(work, server.sockets[0].getsockname()[1], mutation)
        for case, delay, expected in [
            ("fine", 0, 1), ("silent", 0, 2), ("slow600", 600, 1),
            ("slow1500", 1500, 1), ("refused", 0, 2), ("gone", 0, 2), ("no DHCP", 0, 0)
        ]:
            if only and case != only:
                continue
            attempts = clean = 0
            records, errors = [], []
            print(f"\n[{case}]", flush=True)
            backend = "hubport,hubid=0" if case == "no DHCP" else "user"
            proc = await asyncio.create_subprocess_exec(
                "qemu-system-riscv32", "-M", "esp32c3", "-nographic", "-no-reboot",
                "-nic", backend + ",model=open_eth,id=fernnet",
                "-object", "filter-dump,id=trace,netdev=fernnet,file=traffic.pcap",
                "-drive", "file=flash.bin,if=mtd,format=raw",
                "-drive", "file=efuse.bin,if=none,format=raw,id=efuse",
                "-global", "driver=nvram.esp32c3.efuse,property=drive,value=efuse",
                cwd=work, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            lines = []
            try:
                async with asyncio.timeout(25):
                    while line := await proc.stdout.readline():
                        text = line.decode(errors="replace").strip()
                        if text.startswith(("TEST", "Fern:")):
                            print(text, flush=True)
                        lines.append(text)
                        if text.startswith("TEST sleep"):
                            break
                    else:
                        raise AssertionError("guest exited early")
            except Exception:
                print(*lines, sep="\n", file=sys.stderr)
                raise
            finally:
                if proc.returncode is None:
                    proc.terminate()
                await proc.wait()
            uart = "\n".join(lines)
            us, joins = map(int, re.search(r"radio_us=(\d+) joins=(\d+)", uart).groups())
            print(f"{case}: radio {us/1000:.1f} ms, joins {joins}, CONNECTs {attempts}, "
                  f"publishes {len(records)}, DISCONNECTs {clean}", flush=True)
            # IPv4 gateway followed by UDP source port, destination 123 and length 56.
            capture = (work / "traffic.pcap").read_bytes()
            ntp = len(re.findall(rb"\x0a\x00\x02\x02..\x00\x7b\x00\x38", capture, re.S))
            print(f"Gateway SNTP requests: {ntp}", flush=True)
            assert (ntp > 0) == (case != "no DHCP")
            if attempts != expected or joins != 1 or not 0 < us <= 7000000:
                raise RadioMismatch(f"{case}: {attempts} CONNECTs, {joins} joins, {us} us")
            assert not errors, errors
            for private in ("test", "10.0.2.2", "mock", "setup-key"):
                assert private not in uart, private
            assert "TEST AP right" in uart and "TEST station right" in uart
            if expected == 1:
                assert len(records) == 11 and clean == 1 and "failures=0 error=None." in uart
                assert all(cfg["expire_after"] == 9000 for _, cfg in records[:10])
                assert records[-1][0].endswith("/state") and records[-1][1]["bat_mv"] == 3850
                assert records[-1][1]["ts"] is None  # no clock in this network
                assert us >= delay * 1000
            else:
                assert not records and "failures=1" in uart
                if case == "refused":
                    assert "refused login" in uart
                if case == "no DHCP":
                    assert "Check DHCP" in uart and us >= 5900000
                if case == "silent":
                    assert us >= 3900000


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        asyncio.run(run(Path(sys.argv[1] if len(sys.argv) > 1 else tmp).resolve()))
