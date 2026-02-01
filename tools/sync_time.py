import time
import serial
import serial.tools.list_ports
import sys

BAUD = 115200
PING = b"PING\n"
PONG = b"PONG"
TIME_OK = b"TIME_OK"

CDC_SETTLE = 0.25     # время на поднятие USB CDC
WAIT_PONG = 0.2
WAIT_TIME_OK = 0.3
READ_SLEEP = 0.005    # пауза в цикле чтения


def find_candidate_ports():
    """
    Возвращает список потенциальных портов для ESP32,
    кроссплатформенно.
    """
    ports = serial.tools.list_ports.comports()
    candidates = []

    for port in ports:
        dev = port.device.lower()
        desc = (port.description or "").lower()
        hwid = (port.hwid or "").lower()

        # macOS: /dev/cu.usbmodem*
        # Linux: /dev/ttyACM* или /dev/ttyUSB*
        # Windows: COM*
        if dev.startswith(("/dev/cu.usbmodem", "/dev/ttyACM", "/dev/ttyUSB")) or dev.startswith("com"):
            candidates.append(port.device)

    return candidates


def wait_for(ser, token, timeout):
    """
    Ждём конкретный байт-стрим от ESP32 до timeout секунд.
    """
    start = time.time()
    buf = b""

    while time.time() - start < timeout:
        n = ser.in_waiting
        if n:
            buf += ser.read(n)
            if token in buf:
                return True
        time.sleep(READ_SLEEP)
    return False


def main():
    ports = find_candidate_ports()

    if not ports:
        print("ESP32 not found")
        time.sleep(1)
        return

    for port in ports:
        try:
            ser = serial.Serial(
                port,
                BAUD,
                timeout=0,
                write_timeout=0
            )

            time.sleep(CDC_SETTLE)  # ждем стабилизации USB
            ser.reset_input_buffer()

            # ---- PING ----
            ser.write(PING)
            if not wait_for(ser, PONG, WAIT_PONG):
                ser.close()
                continue

            # ---- TIME ----
            ts = int(time.time())
            ser.write(f"TIME:{ts}\n".encode())
            if not wait_for(ser, TIME_OK, WAIT_TIME_OK):
                ser.close()
                continue

            ser.close()
            print(f"Time synced: {ts} ({port})")
            time.sleep(0.5)
            return

        except Exception as e:
            # на Windows/Linux может быть busy порт или permission error
            # пропускаем и идем к следующему
            continue

    print("ESP32 not found")
    time.sleep(1)


if __name__ == "__main__":
    main()
