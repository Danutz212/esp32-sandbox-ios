// Demo for any ESP32: 1.47" ST7789 screen, SSD1306 OLED, microSD, buzzer and
// buttons. Chips with one free SPI port share it between screen and card. Works on ESP32, S3, C3, C5, C6 and H2.
#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Adafruit_SSD1306.h>
#include "pins.h"

#if LCD_SCK != SD_SCK
SPIClass sdSPI(HSPI);
#else
#define sdSPI SPI
#endif
Adafruit_ST7789 lcd(&SPI, LCD_CS, LCD_DC, LCD_RST);
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
GFXcanvas16 view(320, 100);
const int btns[] = BUTTONS;
const int COUNT = sizeof btns / sizeof btns[0];
const char *names[] = {"LEFT", "OK", "RIGHT"};
volatile uint32_t irqs;
void IRAM_ATTR onOk() { irqs++; }
String sd = "no card";
float x = 60, y = 40, vx = 3, vy = 2;
uint32_t frames, mark, was;
float fps;

void setup() {
  Serial.begin(115200);
  Serial.println("demo on " CHIP);
  for (int p : btns) pinMode(p, INPUT_PULLUP);
  attachInterrupt(btns[1], onOk, FALLING);
  ledcAttachChannel(LCD_BL, 5000, 8, 4);  // own timer: tone() uses the first one
  ledcWrite(LCD_BL, 200);
  pinMode(SD_CS, OUTPUT); digitalWrite(SD_CS, HIGH);
  pinMode(LCD_CS, OUTPUT); digitalWrite(LCD_CS, HIGH);
  SPI.begin(LCD_SCK, LCD_SCK == SD_SCK ? SD_MISO : -1, LCD_MOSI, -1);
#if LCD_SCK != SD_SCK
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, -1);
#endif
  if (SD.begin(SD_CS, sdSPI, 20000000)) {
    sd = String((uint32_t)(SD.cardSize() >> 20)) + " MB";
    File h = SD.open("/hello.txt");
    if (h) { Serial.println("hello.txt says: " + h.readStringUntil('\n')); h.close(); }
  }
  Serial.println("SD: " + sd);
  lcd.init(172, 320);
  lcd.setSPISpeed(40000000);
  lcd.setRotation(3);
  lcd.fillScreen(ST77XX_BLACK);
  lcd.fillRect(0, 0, 107, 6, ST77XX_RED); lcd.fillRect(107, 0, 107, 6, ST77XX_GREEN); lcd.fillRect(214, 0, 106, 6, ST77XX_BLUE);
  lcd.setTextColor(ST77XX_WHITE); lcd.setTextSize(3); lcd.setCursor(10, 18); lcd.print(CHIP);
  lcd.setTextSize(2); lcd.setCursor(10, 48); lcd.print("SD: " + sd);
  Wire.begin(OLED_SDA, OLED_SCL);
  Serial.printf("OLED %s\n", oled.begin(SSD1306_SWITCHCAPVCC, 0x3C) ? "ok" : "failed");
  Wire.setClock(400000);
  tone(BUZZER, 880, 150);
}

void loop() {
  uint32_t now = 0;
  for (int i = 0; i < COUNT; i++) if (!digitalRead(btns[i])) now |= 1 << i;
  for (int i = 0; i < COUNT; i++) if ((now & ~was) >> i & 1) { Serial.printf("%s pressed\n", names[i]); tone(BUZZER, 440 << i, 200); }
  was = now;
  x += vx; y += vy;
  if (x < 8 || x > 312) vx = -vx;
  if (y < 8 || y > 92) vy = -vy;
  view.fillScreen(0);
  view.drawRoundRect(0, 0, 320, 100, 8, 0x39E7);
  for (int i = 0; i < COUNT; i++) {
    bool on = now >> i & 1;
    if (on) view.fillRoundRect(16 + i * 100, 36, 88, 28, 6, ST77XX_GREEN); else view.drawRoundRect(16 + i * 100, 36, 88, 28, 6, 0x8410);
    view.setTextSize(2); view.setTextColor(on ? 0 : 0xFFFF); view.setCursor(60 + i * 100 - 6 * strlen(names[i]), 43); view.print(names[i]);
  }
  view.fillCircle(x, y, 7, ST77XX_ORANGE);
  lcd.drawRGBBitmap(0, 72, view.getBuffer(), 320, 100);
  if (++frames % 4 == 0) {
    oled.clearDisplay(); oled.setTextColor(1); oled.setTextSize(2); oled.setCursor(0, 0); oled.print(CHIP);
    oled.setTextSize(1); oled.setCursor(0, 24); oled.printf("%.0f fps  irq %u", fps, (unsigned)irqs); oled.setCursor(0, 36); oled.print("SD " + sd);
    oled.drawRect(0, 52, 128, 10, 1); oled.fillRect(2, 54, (millis() / 20) % 124, 6, 1); oled.display();
  }
  if (millis() - mark >= 1000) { fps = frames * 1000.0 / (millis() - mark); mark = millis(); frames = 0; static int n; if (n++ < 3) Serial.printf("fps %.1f\n", fps); }
}
