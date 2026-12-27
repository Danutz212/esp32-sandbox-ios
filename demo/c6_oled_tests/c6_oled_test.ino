// Boot test for the ESP32-C6: 0.96" SSD1306 OLED and three buttons to GND
#include <Wire.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>
enum { OLED_SDA = 6, OLED_SCL = 7, BTN_LEFT = 2, BTN_OK = 1, BTN_RIGHT = 3 };
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
bool haveOled; int presses, bx = 100, by = 40, dx = 2, dy = 1; uint32_t boots;

void setup() {
  Serial.begin(115200);
  Serial.println("[1/5] setup-start");
  for (int p : {BTN_LEFT, BTN_OK, BTN_RIGHT}) pinMode(p, INPUT_PULLUP);
  Serial.println("[2/5] buttons ok");
  Preferences prefs; prefs.begin("test"); boots = prefs.getUInt("boots") + 1; prefs.putUInt("boots", boots); prefs.end();
  Serial.printf("[3/5] flash ok, start number %lu\n", (unsigned long)boots);
  Wire.begin(OLED_SDA, OLED_SCL, 400000);
  for (int a : {0x3C, 0x3D}) {
    if (haveOled) break;
    Wire.beginTransmission(a);
    if (Wire.endTransmission()) continue;               // always finish what beginTransmission started
    haveOled = oled.begin(SSD1306_SWITCHCAPVCC, a, true, false);
    Serial.printf("[4/5] OLED found at 0x%02X, start %s\n", a, haveOled ? "ok" : "failed");
  }
  if (!haveOled) Serial.println("[4/5] OLED NOT found, check SDA 6 and SCL 7");
  rgbLedWrite(8, 0, 40, 0);
  Serial.println("[5/5] SETUP DONE, the board boots fine");
}

void loop() {
  static bool was[3]; static const int pin[3] = {BTN_LEFT, BTN_OK, BTN_RIGHT}; static const char *name[3] = {"LEFT", "OK", "RIGHT"};
  bool down[3];
  for (int i = 0; i < 3; i++) { down[i] = !digitalRead(pin[i]); if (down[i] && !was[i]) { presses++; Serial.printf("%s pressed\n", name[i]); } was[i] = down[i]; }
  if (haveOled) {
    oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE); oled.setTextSize(2); oled.setCursor(4, 0); oled.print("IT BOOTS!");
    oled.setTextSize(1); oled.setCursor(0, 20); oled.printf("ESP32-C6  start %lu", (unsigned long)boots); oled.setCursor(0, 31); oled.printf("presses: %d", presses);
    static const int x[3] = {0, 48, 90}, w[3] = {42, 36, 38};
    for (int i = 0; i < 3; i++) { if (down[i]) { oled.fillRect(x[i], 50, w[i], 14, SSD1306_WHITE); oled.setTextColor(SSD1306_BLACK); } else { oled.drawRect(x[i], 50, w[i], 14, SSD1306_WHITE); oled.setTextColor(SSD1306_WHITE); } oled.setCursor(x[i] + (w[i] - 6 * strlen(name[i])) / 2 + 1, 53); oled.print(name[i]); }
    bx += dx; by += dy; if (bx < 84 || bx > 122) dx = -dx, bx += dx; if (by < 33 || by > 45) dy = -dy, by += dy; oled.fillCircle(bx, by, 2, SSD1306_WHITE);
    oled.display();
  }
  static uint32_t said; if (millis() - said > 5000) { said = millis(); Serial.printf("still running, %lu s\n", (unsigned long)(said / 1000)); }
  delay(20);
}
