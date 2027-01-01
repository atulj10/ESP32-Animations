# ESP32 OLED Clock & Animations

Displays an NTP-synced date/time clock and looping 1-bit bitmap animations on a 128×64 SSD1306 I2C OLED using an ESP32. Press the **BOOT** button (`GPIO 0`) to cycle between the clock and animations fetched directly from GitHub.

## Project Structure

* `animations/` — Folder containing raw `.bin` animation files (1024 bytes per frame, max 160 KB).
* `esp32_sketch.ino` — Main ESP32 firmware for the NTP clock, button cycling, and downloading/playing `.bin` animations from GitHub.
* `record_to_bin.py` — Screen-records a selected area of your monitor and saves it as a `.bin` file inside `animations/`.
* `record_to_h.py` — Older/alternative recorder that converts captured frames into a C header (`.h`) file for embedding directly in flash.
* `yt_oled.py` — Helper script for capturing/streaming YouTube video frames to the OLED.

## Requirements

### Python (for recording scripts)
```bash
pip install mss pillow pyserial
```
*(Uses built-in `tkinter` for the screen selection box.)*

### Arduino IDE (for ESP32)
Install the following libraries from the Library Manager:
* **Adafruit GFX Library**
* **Adafruit SSD1306**

*(Standard ESP32 libraries like `WiFi`, `HTTPClient`, `WiFiClientSecure`, `Wire`, and `time` are included with the ESP32 board package.)*

## Wiring (SSD1306 I2C OLED → ESP32)
* `VCC` → `3.3V`
* `GND` → `GND`
* `SDA` → `GPIO 21`
* `SCL` → `GPIO 22`

## How to Run

### 1. Upload the ESP32 Code
1. Open `esp32_sketch.ino` in Arduino IDE.
2. Replace the placeholder Wi-Fi credentials with your real network details:
   ```cpp
   const char* ssid = "your_wifi_name";
   const char* password = "your_wifi_password";
   ```
   *(Do **not** push your real Wi-Fi name and password back to a public repo.)*
3. Update `BASE_URL` if you fork this repo, and match `animNames[]` / `animFiles[]` to the files inside your `animations/` folder.
4. Select your **ESP32 Dev Module** board and port, then click **Upload**.

### 2. Record & Add a New Animation
1. Run the recorder:
   ```bash
   python record_to_bin.py
   ```
2. Type a file name when prompted (saved automatically to `animations/<name>.bin`).
3. Drag the green box over the video you want to capture and release to start recording.
4. Commit and push the new `.bin` file to `animations/` on GitHub:
   ```bash
   git add animations/
   git commit -m "Add new animation"
   git push origin master
   ```
5. Add the new display name and filename to `animNames[]` and `animFiles[]` in `esp32_sketch.ino`, then re-upload.