// Demo for the ESP32-C3 build: 0.96" SSD1306 on I2C, three buttons, buzzer.
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>

#define BTN_LEFT   1
#define BTN_OK     2
#define BTN_RIGHT  3
#define BUZZER     0
#define OLED_SDA   8
#define OLED_SCL   9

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
  Serial.printf("C3 demo, start #%d\n", runs);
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
  oled.printf("C3 mini  #%d  %2.0f fps", runs, fps);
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
