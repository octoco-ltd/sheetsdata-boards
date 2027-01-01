"""Give one new Fern a setup password. Requires esptool and esp-idf-nvs-partition-gen."""
import argparse
from pathlib import Path
import secrets
import string
import subprocess
import sys
import tempfile


def make_identity(directory, key):
    csv = directory / "identity.csv"
    csv.write_text("key,type,encoding,value\nfern,namespace,,\nkey,data,string," + key + "\n")
    subprocess.run([sys.executable, "-m", "esp_idf_nvs_partition_gen", "generate",
                    csv.name, "identity.bin", "0x4000"], cwd=directory, check=True)
    image = directory / "identity.bin"
    if image.stat().st_size != 0x4000:
        raise SystemExit("Unexpected identity size.")
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    args = parser.parse_args()
    tool = [sys.executable, "-m", "esptool", "--chip", "esp32c3", "--port", args.port,
            "--before", "no_reset", "--after", "no_reset", "--no-stub"]
    with open("/dev/tty", "w") as terminal, tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        current = work / "current.bin"
        subprocess.run(tool + ["read_flash", "0x310000", "0x4000", current], check=True)
        if current.read_bytes() != b"\xff" * 0x4000:
            raise SystemExit("Identity area already in use. Leaving it alone.")
        key = "".join(secrets.choice(string.ascii_letters + string.digits) for _ in range(16))
        image = make_identity(work, key)
        subprocess.run(tool + ["write_flash", "0x310000", image], check=True)
        verify = work / "readback.bin"
        subprocess.run(tool + ["read_flash", "0x310000", "0x4000", verify], check=True)
        if verify.read_bytes() != image.read_bytes():
            raise SystemExit("Identity verification failed. Follow password recovery instructions.")
        print("Keep this Fern setup password private:", key, file=terminal, flush=True)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError:
        raise SystemExit("That didn't work, and there is no password yet. The reason is a few lines above. Is the "
                         "port right, and is Fern in the loader? If the next try finds the identity area in use, "
                         "follow 'Lost password' in README.md.") from None
