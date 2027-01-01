#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <time.h>

// ================= DISPLAY & BUTTON CONFIG =================
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_SDA 21
#define OLED_SCL 22
#define OLED_ADDR 0x3C
#define BOOT_BTN 0

#define FRAME_SIZE 1024     // 128 * 64 / 8 bytes
#define FRAME_DELAY_MS 100  // ~10 FPS

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ================= WIFI & TIME =================
const char* ssid = "your_wifi_ssi(i.e. name of wifi)";
const char* password = "your_wifi_password";

// IST (UTC +5:30 = 19800 seconds)
const long gmtOffset_sec = 19800;
const int daylightOffset_sec = 0;
const char* ntpServer = "pool.ntp.org";

// ================= GITHUB ANIMATIONS =================
const char* BASE_URL = "https://raw.githubusercontent.com/atulj10/ESP32-Animations/master/animations/";

const char* animNames[] = {
  "Goku Running",
  "Luffy Animation",
  "Rainbow Cat",
  "Zoro Animation",
  "Batman Logo"
};

// Just add the new .bin filename here!
const char* animFiles[] = {
  "goku_runnning.bin",
  "luffy_animation.bin",
  "rainbow_cat.bin",
  "zoro_animation.bin",
  "batman_logo_animation.bin"
};

const int NUM_ANIMS = sizeof(animFiles) / sizeof(animFiles[0]);

// Mode 0 = Clock, Mode 1..NUM_ANIMS = GitHub animations
int currentMode = 0;
int lastBtnState = HIGH;
unsigned long lastBtnPress = 0;
const unsigned long DEBOUNCE_DELAY = 250;

// Dynamic RAM buffer for the currently loaded animation
uint8_t* animBuffer = nullptr;
int totalFrames = 0;
int currentFrame = 0;
unsigned long lastFrameTick = 0;

String lastError = "";

// ================= DOWNLOAD .BIN FROM GITHUB =================
bool loadAnimationFromGitHub(const char* name, const char* fileName) {
  lastError = "";
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(10, 20);
  display.print("Loading:");
  display.setCursor(10, 34);
  display.print(name);
  display.display();

  // Free previous animation from RAM
  if (animBuffer != nullptr) {
    free(animBuffer);
    animBuffer = nullptr;
    totalFrames = 0;
  }

  // Reconnect Wi-Fi if dropped
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.begin(ssid, password);
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
      delay(300);
      attempts++;
    }
    if (WiFi.status() != WL_CONNECTED) {
      lastError = "No WiFi";
      return false;
    }
  }

  // Build full raw URL + unique Unix timestamp cache-buster
  time_t nowEpoch = time(nullptr);
  String url = String(BASE_URL) + String(fileName) + "?v=" + String((unsigned long)nowEpoch);

  WiFiClientSecure client;
  client.setInsecure();
  client.setHandshakeTimeout(12);

  HTTPClient http;
  http.setTimeout(15000);
  http.useHTTP10(true);  // More reliable on ESP32 than chunked HTTP/1.1

  if (!http.begin(client, url)) {
    lastError = "HTTP begin fail";
    return false;
  }

  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

  int httpCode = http.GET();
  if (httpCode != HTTP_CODE_OK) {
    lastError = "HTTP " + String(httpCode);
    http.end();
    return false;
  }

  int len = http.getSize();
  if (len <= 0) {
    lastError = "Bad len: " + String(len);
    http.end();
    return false;
  }
  if (len > 163840) {
    lastError = "Too big: " + String(len / 1024) + "KB";
    http.end();
    return false;
  }
  if ((len % FRAME_SIZE) != 0) {
    lastError = "Size %1024 != 0";
    http.end();
    return false;
  }

  animBuffer = (uint8_t*)malloc(len);
  if (!animBuffer) {
    lastError = "RAM full (" + String(ESP.getFreeHeap() / 1024) + "KB)";
    http.end();
    return false;
  }

  WiFiClient* stream = http.getStreamPtr();
  int bytesRead = 0;
  unsigned long start = millis();
  while ((http.connected() || stream->available() > 0) && bytesRead < len && (millis() - start < 15000)) {
    size_t avail = stream->available();
    if (avail) {
      int toRead = min((int)avail, len - bytesRead);
      int r = stream->readBytes(animBuffer + bytesRead, toRead);
      bytesRead += r;
    } else {
      delay(5);
    }
  }
  http.end();

  if (bytesRead == len) {
    totalFrames = len / FRAME_SIZE;
    currentFrame = 0;
    lastFrameTick = 0;
    return true;
  }

  lastError = "Read " + String(bytesRead) + "/" + String(len);
  free(animBuffer);
  animBuffer = nullptr;
  return false;
}

// ================= SCREENS =================
void drawClockScreen() {
  struct tm timeinfo;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  if (!getLocalTime(&timeinfo, 10)) {
    display.setTextSize(1);
    display.setCursor(20, 28);
    display.print("Syncing time...");
    display.display();
    return;
  }

  char dayStr[16], dateStr[20], timeStr[16];
  strftime(dayStr, sizeof(dayStr), "%A", &timeinfo);          // e.g. Friday
  strftime(dateStr, sizeof(dateStr), "%d %b", &timeinfo);     // e.g. 01 Jan
  strftime(timeStr, sizeof(timeStr), "%I:%M %p", &timeinfo);  // e.g. 12:07 PM

  // Day of week centered at top (small)
  display.setTextSize(1);
  int dayX = max(0, (SCREEN_WIDTH - (int)strlen(dayStr) * 6) / 2);
  display.setCursor(dayX, 6);
  display.print(dayStr);

  // Date large and centered in the middle
  display.setTextSize(2);
  int dateX = max(0, (SCREEN_WIDTH - (int)strlen(dateStr) * 12) / 2);
  display.setCursor(dateX, 22);
  display.print(dateStr);

  // Time smaller and centered at the bottom
  display.setTextSize(1);
  int timeX = max(0, (SCREEN_WIDTH - (int)strlen(timeStr) * 6) / 2);
  display.setCursor(timeX, 48);
  display.print(timeStr);

  display.display();
}

void drawAnimationScreen() {
  if (!animBuffer || totalFrames == 0) return;

  unsigned long now = millis();
  if (now - lastFrameTick >= FRAME_DELAY_MS) {
    lastFrameTick = now;
    display.clearDisplay();
    display.drawBitmap(
      0, 0,
      animBuffer + (currentFrame * FRAME_SIZE),
      SCREEN_WIDTH, SCREEN_HEIGHT,
      SSD1306_WHITE
    );
    display.display();
    currentFrame = (currentFrame + 1) % totalFrames;
  }
}

// ================= SETUP =================
void setup() {
  pinMode(BOOT_BTN, INPUT_PULLUP);
  Wire.begin(OLED_SDA, OLED_SCL);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    while (true);
  }

  display.setRotation(0);
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(12, 24);
  display.print("Connecting WiFi...");
  display.display();

  WiFi.begin(ssid, password);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
    struct tm timeinfo;
    getLocalTime(&timeinfo, 5000);
  }
}

// ================= LOOP =================
void loop() {
  unsigned long now = millis();

  // Press BOOT button to cycle:
  // Clock -> Goku Running -> Luffy -> Rainbow Cat -> Zoro -> Batman Logo -> Clock
  int btnState = digitalRead(BOOT_BTN);
  if (btnState == LOW && lastBtnState == HIGH && (now - lastBtnPress > DEBOUNCE_DELAY)) {
    lastBtnPress = now;
    currentMode = (currentMode + 1) % (NUM_ANIMS + 1);

    if (currentMode > 0) {
      int animIndex = currentMode - 1;
      if (!loadAnimationFromGitHub(animNames[animIndex], animFiles[animIndex])) {
        display.clearDisplay();
        display.setTextSize(1);
        display.setCursor(10, 20);
        display.print("Download failed!");
        display.setCursor(10, 36);
        display.print(lastError);
        display.display();
        delay(2000);
      }
    } else {
      // Free animation RAM when returning to Clock mode
      if (animBuffer != nullptr) {
        free(animBuffer);
        animBuffer = nullptr;
        totalFrames = 0;
      }
    }
  }
  lastBtnState = btnState;

  if (currentMode == 0) {
    static unsigned long lastClockDraw = 0;
    if (now - lastClockDraw >= 500) {
      lastClockDraw = now;
      drawClockScreen();
    }
  } else {
    drawAnimationScreen();
  }
}