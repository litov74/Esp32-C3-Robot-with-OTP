# Mini Robot with OTP on Screen

## What You Need
1. Add your `SECRET_KEY` into the sketch.
2. Add your Wi-Fi `SSID` and `PASS` into the sketch.
3. Compile and upload the sketch. Enjoy!

## Preparing
1. Once run "pip install platformio pyinstaller -r tools/requirements.txt"
2. To build ESP32 firmware & desktop app run "python scripts/build_all.py"

## Wiring & Additional Info
1. Hardware used for this project:
   - ESP32-C3
   - MPU-6050 (Gyroscope & Accelerometer)
   - SSD1306 OLED (or similar)
2. MPU-6050 & SSD1306 are connected to software SDA/SCL pins (7, 8).  
   You can also use default hardware pins (2, 3), but check the documentation carefully.
3. Simply shake your board to see animations and OTP generation.
4. On cheap ESP32 boards (around $1.5), the onboard wiring may be incorrect:
   - To flash it successfully, press and hold **both** the reboot and flash buttons.
   - Release the reboot button first, then release the flash button.
5. Be careful with your prototyping board; bad contacts may cause startup errors, resulting in messy logs or no output.

---

Any forks are welcome! 😉
