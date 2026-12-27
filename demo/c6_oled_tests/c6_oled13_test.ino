// Boot test for the ESP32-C6: 1.3" SH1106 OLED and three buttons to GND
#include <Wire.h>
#include <U8g2lib.h>
enum { OLED_SDA = 6, OLED_SCL = 7, BTN_LEFT = 2, BTN_OK = 1, BTN_RIGHT = 3 };
U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);
static const int pin[3] = {BTN_LEFT, BTN_OK, BTN_RIGHT}; static const char *name[3] = {"LEFT", "OK", "RIGHT"};
int presses; bool was[3];
void setup() {
  Serial.begin(115200); Serial.println("[1/3] setup-start");
  for (int p : pin) pinMode(p, INPUT_PULLUP);
  Wire.begin(OLED_SDA, OLED_SCL); Wire.beginTransmission(0x3C); Serial.printf("[2/3] OLED at 0x3C: %s\n", Wire.endTransmission() ? "NOT found, check SDA 6 and SCL 7" : "found");
  oled.setBusClock(400000); oled.begin(); Serial.println("[3/3] SETUP DONE");
}
void loop() {
  oled.clearBuffer(); oled.drawFrame(0, 0, 128, 64); oled.setFont(u8g2_font_ncenB12_tr); oled.drawStr(12, 20, "SH1106 OK"); oled.setFont(u8g2_font_6x10_tr);
  char b[24]; snprintf(b, sizeof b, "1.3 inch  presses %d", presses); oled.drawStr(4, 36, b);
  static const int x[3] = {4, 48, 86}, w[3] = {40, 34, 38};
  for (int i = 0; i < 3; i++) {
    bool d = !digitalRead(pin[i]); if (d && !was[i]) { presses++; Serial.printf("%s pressed\n", name[i]); } was[i] = d;
    if (d) oled.drawBox(x[i], 44, w[i], 15); else oled.drawFrame(x[i], 44, w[i], 15);
    oled.setDrawColor(!d); oled.drawStr(x[i] + (w[i] - 6 * (int)strlen(name[i])) / 2, 55, name[i]); oled.setDrawColor(1);
  }
  oled.sendBuffer(); delay(20);
}
