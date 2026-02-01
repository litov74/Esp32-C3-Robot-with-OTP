import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FW = ROOT / "firmware"
OUT = ROOT / "build"

def main():
    OUT.mkdir(exist_ok=True)

    subprocess.check_call([
        "pio", "run",
        "--environment", "esp32c3"
    ], cwd=FW)

    bin_src = FW / ".pio" / "build" / "esp32c3" / "firmware.bin"
    bin_dst = OUT / "esp32_firmware.bin"

    bin_dst.write_bytes(bin_src.read_bytes())
    print("Firmware built:", bin_dst)

if __name__ == "__main__":
    main()
