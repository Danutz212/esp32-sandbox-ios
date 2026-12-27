// Esp32 Sandbox parts demo for the ESP32-S3 DevKitC-1: every new part at once.
// Touch draws, the knob and the joystick are measured, the encoder sets the tone, the button on the encoder plays it,
// the remote's keys show up on the screen, and code 0x45 goes out through the IR LED when the joystick is pressed.
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <ESP_I2S.h>
#include <Adafruit_NeoPixel.h>
#include <IRremote.hpp>
enum { LCD_SCK = 12, LCD_MOSI = 11, LCD_CS = 10, LCD_DC = 9, LCD_RST = 14, LCD_BL = 21, TOUCH_CS = 47, TOUCH_DO = 13, TOUCH_IRQ = 48,
       POT1 = 1, BAT_ADC = 2, JOY1_X = 4, JOY1_Y = 5, JOY1_SW = 6, IR_RX = 7, IR_TX = 8, ENC1_CLK = 15, ENC1_DT = 16, ENC1_SW = 17, STRIP1 = 18, I2S_LRC = 39, I2S_BCLK = 40, I2S_DIN = 41, LED1 = 42 };
struct Screen : lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 p; lgfx::Bus_SPI b; lgfx::Touch_XPT2046 t;
  Screen() {
    auto c = b.config(); c.spi_host = SPI2_HOST; c.freq_write = 40000000; c.pin_sclk = LCD_SCK; c.pin_mosi = LCD_MOSI; c.pin_miso = TOUCH_DO; c.pin_dc = LCD_DC; b.config(c); p.setBus(&b);
    auto d = p.config(); d.pin_cs = LCD_CS; d.pin_rst = LCD_RST; d.bus_shared = true; d.readable = false; d.offset_rotation = 2; p.config(d);
    auto k = t.config(); k.x_min = 3850; k.x_max = 200; k.y_min = 200; k.y_max = 3850; k.pin_int = TOUCH_IRQ; k.bus_shared = true; k.spi_host = SPI2_HOST; k.freq = 1000000; k.pin_sclk = LCD_SCK; k.pin_mosi = LCD_MOSI; k.pin_miso = TOUCH_DO; k.pin_cs = TOUCH_CS; k.offset_rotation = 2; t.config(k); p.setTouch(&t); setPanel(&p);
  }
} lcd;
Adafruit_NeoPixel ring(16, STRIP1, NEO_GRB + NEO_KHZ800); I2SClass i2s; volatile int turns = 0; char ir[40] = "press a key"; const int RATE = 22050;
void IRAM_ATTR onClk() { turns = turns + (digitalRead(ENC1_DT) ? 1 : -1); }
int pitch() { return constrain(440 + turns * 20, 100, 2000); }
void sound(void *) {                                             // a soft tone while the encoder is pressed
  static int16_t b[256]; float ph = 0, v = 0;
  for (;;) { float want = !digitalRead(ENC1_SW) ? 9000 : 0; for (int i = 0; i < 256; i += 2) { v += (want - v) * .004f; ph += pitch() / (float)RATE; if (ph >= 1) ph -= 1; float x = ph < .5f ? ph * 4 - 1 : 3 - ph * 4; b[i] = b[i + 1] = (int16_t)(x * v); } i2s.write((uint8_t *)b, sizeof b); }
}
void row(int y, const char *name, const char *val, float bar) {
  lcd.setTextSize(2); lcd.setTextColor(0x9CD3, 0); lcd.setCursor(8, y); lcd.print(name); lcd.setTextColor(0xFFFF, 0); lcd.setCursor(104, y); lcd.print(val);
  if (bar >= 0) { int w = (int)(224 * constrain(bar, 0.f, 1.f)); lcd.fillRect(8, y + 19, w, 5, 0xFB40); lcd.fillRect(8 + w, y + 19, 224 - w, 5, 0x2945); }
}
void setup() {
  Serial.begin(115200); pinMode(LCD_BL, OUTPUT); digitalWrite(LCD_BL, HIGH); pinMode(JOY1_SW, INPUT_PULLUP); pinMode(ENC1_SW, INPUT_PULLUP); pinMode(ENC1_CLK, INPUT); pinMode(ENC1_DT, INPUT); attachInterrupt(ENC1_CLK, onClk, FALLING);
  lcd.init(); lcd.fillScreen(0); lcd.setTextSize(2); lcd.setTextColor(0xFFE0); lcd.setCursor(8, 6); lcd.print("Parts demo"); lcd.drawRect(6, 206, 228, 108, 0x4208); lcd.setTextSize(1); lcd.setTextColor(0x8410); lcd.setCursor(12, 212); lcd.print("draw here"); lcd.fillRect(178, 210, 52, 14, 0x4208); lcd.setCursor(190, 213); lcd.setTextColor(0xFFFF); lcd.print("clear");
  ring.begin(); ledcAttach(LED1, 5000, 10); IrReceiver.begin((uint_fast8_t)IR_RX); IrSender.begin((uint_fast8_t)IR_TX);
  i2s.setPins(I2S_BCLK, I2S_LRC, I2S_DIN); if (!i2s.begin(I2S_MODE_STD, RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) Serial.println("I2S failed");
  xTaskCreatePinnedToCore(sound, "sound", 4096, nullptr, 5, nullptr, 0); Serial.println("Parts demo ready");
}
void loop() {
  static uint32_t t = 0; static bool was = false; char s[40]; int32_t x, y;
  if (lcd.getTouch(&x, &y)) { if (x > 178 && y > 208 && y < 226) { lcd.fillRect(8, 226, 224, 86, 0); } else if (x > 9 && x < 230 && y > 228 && y < 310) lcd.fillCircle(x, y, 2, lcd.color888(255 - turns * 9, 200, 80 + turns * 9)); }
  if (IrReceiver.decode()) { snprintf(ir, sizeof ir, "0x%02X%s   ", (unsigned)IrReceiver.decodedIRData.command, IrReceiver.decodedIRData.flags & IRDATA_FLAGS_IS_REPEAT ? " again" : "      "); Serial.printf("IR address 0x%02X command %s\n", (unsigned)IrReceiver.decodedIRData.address, ir); IrReceiver.resume(); }
  bool sw = !digitalRead(JOY1_SW); if (sw && !was) { IrSender.sendNEC(0x00, 0x45, 0); Serial.println("IR sent"); } was = sw;
  if (millis() - t < 40) { delay(4); return; }
  t = millis(); int mv = analogReadMilliVolts(POT1), jx = analogRead(JOY1_X), jy = analogRead(JOY1_Y), bat = analogReadMilliVolts(BAT_ADC) * 2;
  ledcWrite(LED1, mv * 1023 / 3200);
  snprintf(s, sizeof s, "%.2f V ", mv / 1000.f); row(34, "Knob", s, mv / 3200.f);
  snprintf(s, sizeof s, "%4d %4d", jx, jy); row(66, "Stick", s, -1);
  snprintf(s, sizeof s, "%d Hz  ", pitch()); row(96, "Tone", s, pitch() / 2000.f);
  snprintf(s, sizeof s, "%.2f V ", bat / 1000.f); row(128, "Battery", s, (bat - 3300) / 900.f);
  row(160, "Remote", ir, -1);
  for (int i = 0; i < 16; i++) ring.setPixelColor(i, ring.gamma32(ring.ColorHSV(i * 4096 + millis() * 16, 255, 30 + mv / 16))); ring.show();
}
