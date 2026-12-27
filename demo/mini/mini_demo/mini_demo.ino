// Demo for the thumb-sized boards: 0.96" SSD1306 on I2C, three buttons, buzzer.
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>

// Pins of each board, the same as in Esp32 Sandbox
#if CONFIG_IDF_TARGET_ESP32S3         // ESP32-S3 Super Mini
#define NAME "S3 mini"
enum { OLED_SDA = 8, OLED_SCL = 9, BUZZER = 11, BTN_LEFT = 6, BTN_OK = 5, BTN_RIGHT = 4 };
#elif CONFIG_IDF_TARGET_ESP32C6       // ESP32-C6 Super Mini
#define NAME "C6 mini"
enum { OLED_SDA = 20, OLED_SCL = 19, BUZZER = 3, BTN_LEFT = 2, BTN_OK = 1, BTN_RIGHT = 0 };
#elif CONFIG_IDF_TARGET_ESP32H2       // ESP32-H2 Super Mini
#define NAME "H2 mini"
enum { OLED_SDA = 12, OLED_SCL = 11, BUZZER = 5, BTN_LEFT = 4, BTN_OK = 1, BTN_RIGHT = 0 };
#elif CONFIG_IDF_TARGET_ESP32C5       // ESP32-C5 Mini
#define NAME "C5 mini"
enum { OLED_SDA = 9, OLED_SCL = 10, BUZZER = 8, BTN_LEFT = 0, BTN_OK = 1, BTN_RIGHT = 4 };
#elif CONFIG_IDF_TARGET_ESP32C3       // ESP32-C3 Super Mini
#define NAME "C3 mini"
enum { OLED_SDA = 8, OLED_SCL = 9, BUZZER = 0, BTN_LEFT = 1, BTN_OK = 2, BTN_RIGHT = 3 };
#else                                 // TinyPICO
#define NAME "TinyPICO"
enum { OLED_SDA = 21, OLED_SCL = 22, BUZZER = 4, BTN_LEFT = 25, BTN_OK = 26, BTN_RIGHT = 27 };
#endif

Adafruit_SSD1306 oled(128, 64, &Wire, -1);
Preferences prefs;
const int pins[3] = {BTN_LEFT, BTN_OK, BTN_RIGHT};
const char *names[3] = {"LEFT", "OK", "RIGHT"};
const char *items[] = {"Snake", "Pong", "Settings", "About"};
int sel = 0, runs = 0;
bool was[3];
uint32_t frames, fpsAt;
float fps;

void setup() {
  Serial.begin(115200);
  for (int p : pins) pinMode(p, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);
  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(400000);
  if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) Serial.println("OLED not found");
  prefs.begin("demo");
  runs = prefs.getInt("runs", 0) + 1;
  prefs.putInt("runs", runs);
  Serial.printf(NAME " demo, start #%d\n", runs);
  tone(BUZZER, 1200, 80);
}

void loop() {
  for (int i = 0; i < 3; i++) {
    bool down = !digitalRead(pins[i]);
    if (down && !was[i]) {
      Serial.printf("%s pressed\n", names[i]);
      if (i == 0) sel = (sel + 3) % 4;
      if (i == 2) sel = (sel + 1) % 4;
      tone(BUZZER, i == 1 ? 1760 : 880, 50);
    }
    was[i] = down;
  }
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.printf(NAME "  #%d  %2.0f fps", runs, fps);
  oled.drawFastHLine(0, 11, 128, SSD1306_WHITE);
  for (int i = 0; i < 4; i++) {
    int y = 17 + i * 12;
    if (i == sel) {
      oled.fillRoundRect(0, y - 2, 84, 12, 3, SSD1306_WHITE);
      oled.setTextColor(SSD1306_BLACK);
      if (was[1]) oled.fillTriangle(72, y, 72, y + 7, 78, y + 3, SSD1306_BLACK);
    } else oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(6, y);
    oled.print(items[i]);
  }
  float a = millis() / 400.0;
  oled.drawCircle(107, 39, 16, SSD1306_WHITE);
  oled.drawLine(107, 39, 107 + 13 * cos(a), 39 + 13 * sin(a), SSD1306_WHITE);
  oled.display();
  if (++frames, millis() - fpsAt >= 1000) {
    fps = frames * 1000.0 / (millis() - fpsAt);
    fpsAt = millis(); frames = 0;
  }
}
