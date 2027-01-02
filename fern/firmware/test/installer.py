"""Exercise provision.py with the real NVS generator and an in-memory flash area."""
from contextlib import nullcontext
import io
from pathlib import Path
import re
import subprocess
import sys
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import provision

table = (Path(provision.__file__).parent / "partitions.csv").read_text()
assert "\nidentity,data,nvs,0x310000,0x4000\n" in table


def check(case):
    flash = b"\xff" * 16384 if case != "occupied" else b"x" * 16384
    writes = reads = 0
    terminal = io.StringIO()
    run = subprocess.run

    def loader(args, **kwargs):
        nonlocal flash, writes, reads
        assert terminal.getvalue() == ""
        if args[2] != "esptool":
            return run(args, **kwargs)
        if "read_flash" in args:
            assert args[-3:-1] == ["0x310000", "0x4000"]
            reads += 1
            args[-1].write_bytes(flash)
        else:
            assert args[-3:-1] == ["write_flash", "0x310000"] and reads == 1
            writes += 1
            flash = args[-1].read_bytes()
            if case == "corrupt":
                flash = flash[:-1] + bytes([flash[-1] ^ 1])

    with patch.object(provision, "open", create=True, return_value=nullcontext(terminal)), \
            patch.object(subprocess, "run", loader), \
            patch.object(sys, "argv", ["provision.py", "dummy"]):
        try:
            provision.main()
        except SystemExit as exc:
            assert case != "ok" and not terminal.getvalue()
            assert ("already in use" if case == "occupied" else "verification failed") in str(exc)
        else:
            assert case == "ok" and len(flash) == 16384, (case, len(flash), reads, writes)
            key = terminal.getvalue().strip().split()[-1]
            assert re.fullmatch("[a-zA-Z0-9]{16}", key) and key.encode() + b"\0" in flash
    assert (reads, writes) == ((1, 0) if case == "occupied" else (2, 1))


for scenario in ("ok", "occupied", "corrupt"):
    check(scenario)
print("Provisioning verified, including nonblank flash and failed readback.")
