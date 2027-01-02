"""Give one new Gander a setup password. First: python -m pip install esptool==5.7.0 esp-idf-nvs-partition-gen==0.4.0"""
import argparse
import contextlib
from pathlib import Path
import secrets
import string
import subprocess
import sys
import tempfile


def make_identity(directory, key):
    csv = directory / "identity.csv"
    csv.write_text("key,type,encoding,value\ngander,namespace,,\nkey,data,string," + key + "\n")
    subprocess.run([sys.executable, "-m", "esp_idf_nvs_partition_gen", "generate",
                    csv.name, "identity.bin", "0x4000"], cwd=directory, check=True)
    image = directory / "identity.bin"
    if image.stat().st_size != 0x4000:
        raise SystemExit("Unexpected identity size.")
    return image


def screen():
    """The password goes to the screen, not into a file that catches the output. Windows has no /dev/tty."""
    try:
        return open("CONOUT$" if sys.platform == "win32" else "/dev/tty", "w")
    except OSError:
        return contextlib.nullcontext(sys.stdout)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    args = parser.parse_args()
    tool = [sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", args.port,
            "--before", "no-reset", "--after", "no-reset"]
    with screen() as terminal, tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        current = work / "current.bin"
        subprocess.run(tool + ["read-flash", "0x310000", "0x4000", current], check=True)
        if current.read_bytes() != b"\xff" * 0x4000:
            raise SystemExit("This Gander already has a setup password. Nothing was changed. Lost it? See README.md.")
        key = "".join(secrets.choice(string.ascii_letters + string.digits) for _ in range(16))
        image = make_identity(work, key)
        subprocess.run(tool + ["write-flash", "0x310000", image], check=True)
        verify = work / "readback.bin"
        subprocess.run(tool + ["read-flash", "0x310000", "0x4000", verify], check=True)
        if verify.read_bytes() != image.read_bytes():
            raise SystemExit("The password did not arrive whole. Check the cable and see README.md.")
        print("Keep this Gander setup password private:", key, file=terminal, flush=True)


if __name__ == "__main__":
    main()
