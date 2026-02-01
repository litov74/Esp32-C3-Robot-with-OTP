import subprocess
import sys
import platform
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"
OUT = ROOT / "build"

def run(cmd):
    subprocess.check_call(cmd, cwd=ROOT)

def build_windows():
    run([
        "pyinstaller",
        "--onefile",
        "--noconsole",
        "--name", "ESP32_Time_Sync",
        str(TOOLS / "sync_time.py")
    ])

def build_macos():
    run([
        "pyinstaller",
        "--windowed",
        "--name", "ESP32_Time_Sync",
        str(TOOLS / "sync_time.py")
    ])

    app = ROOT / "dist" / "ESP32_Time_Sync.app"
    dmg = OUT / "ESP32_Time_Sync.dmg"

    subprocess.check_call([
        "hdiutil", "create",
        "-volname", "ESP32 Time Sync",
        "-srcfolder", str(app),
        "-ov",
        "-format", "UDZO",
        str(dmg)
    ])

def main():
    OUT.mkdir(exist_ok=True)

    system = platform.system()
    if system == "Windows":
        build_windows()
    elif system == "Darwin":
        build_macos()
    else:
        print("Desktop build skipped (Linux)")

if __name__ == "__main__":
    main()
