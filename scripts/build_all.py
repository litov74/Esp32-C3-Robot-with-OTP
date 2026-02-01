import subprocess
import sys

def run(script):
    subprocess.check_call([sys.executable, script])

def main():
    run("build_firmware.py")
    run("build_desktop.py")
    print("Build complete")

if __name__ == "__main__":
    main()
