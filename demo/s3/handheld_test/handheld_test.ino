// Test firmware for the handheld prototype: 1.47" ST7789 172x320, 10 buttons,
// microSD on its own SPI bus, buzzer. Uses LovyanGFX.
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <SPI.h>
#include <SD.h>
#include <Preferences.h>

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;
public:
  LGFX() {
    { auto c = bus.config();
      c.spi_host = SPI2_HOST; c.spi_mode = 0;
      c.freq_write = 40000000; c.freq_read = 16000000;
      c.spi_3wire = false; c.use_lock = true; c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk = 12; c.pin_mosi = 11; c.pin_miso = -1; c.pin_dc = 9;
      bus.config(c); panel.setBus(&bus); }
    { auto c = panel.config();
      c.pin_cs = 10; c.pin_rst = 14; c.pin_busy = -1;
      c.panel_width = 172; c.panel_height = 320;
      c.offset_x = 34; c.offset_y = 0;
      c.readable = false; c.invert = true; c.rgb_order = true;
      c.bus_shared = false;
      panel.config(c); }
    { auto c = light.config();
      c.pin_bl = 13; c.invert = false; c.freq = 12000; c.pwm_channel = 7;
      light.config(c); panel.setLight(&light); }
    setPanel(&panel);
  }
};

LGFX lcd;
LGFX_Sprite fb(&lcd);
SPIClass sdSPI(HSPI);
Preferences prefs;

struct Btn { const char *name; uint8_t pin; int x, y, w, h; };
const Btn btns[] = {
  {"U", 4, 46, 60, 24, 24}, {"D", 5, 46, 108, 24, 24},
  {"L", 6, 22, 84, 24, 24}, {"R", 7, 70, 84, 24, 24},
  {"A", 15, 274, 84, 24, 24}, {"B", 16, 250, 108, 24, 24},
  {"X", 17, 250, 60, 24, 24}, {"Y", 18, 226, 84, 24, 24},
  {"SEL", 1, 116, 140, 38, 18}, {"START", 2, 162, 140, 46, 18},
};

String sdInfo = "no card";
volatile uint32_t irqs = 0;
void IRAM_ATTR onStart() { irqs++; }
float bx = 160, by = 80, vx = 2.4, vy = 1.7;
uint32_t frames, fpsAt, boots;
float fps;
int bright = 255;
uint32_t was = 0;
uint32_t beepEnd = 0;
void beep(int hz, int ms) { ledcWriteTone(21, hz); beepEnd = millis() + ms; }

void setup() {
  Serial.begin(115200);
  Serial.println("handheld test booting");
  for (auto &b : btns) pinMode(b.pin, INPUT_PULLUP);
  attachInterrupt(2, onStart, FALLING);
  lcd.init();
  lcd.setRotation(1);
  lcd.setBrightness(bright);
  lcd.fillScreen(TFT_NAVY);
  fb.setColorDepth(16);
  Serial.printf("sprite %s, heap %u, psram %u\n",
                fb.createSprite(320, 172) ? "ok" : "FAILED",
                ESP.getFreeHeap(), ESP.getPsramSize());

  prefs.begin("test");
  boots = prefs.getUInt("boots", 0) + 1;
  prefs.putUInt("boots", boots);
  Serial.printf("boot count %u\n", boots);

  sdSPI.begin(39, 40, 38, 41);
  if (SD.begin(41, sdSPI, 20000000)) {
    sdInfo = String((uint32_t)(SD.cardSize() >> 20)) + " MB";
    Serial.printf("SD ok: %s\n", sdInfo.c_str());
    File r = SD.open("/");
    while (File f = r.openNextFile()) {
      Serial.printf("  %s  %u\n", f.name(), (unsigned)f.size());
      f.close();
    }
    File w = SD.open("/boots.txt", FILE_WRITE);
    if (w) { w.printf("boot %u\n", boots); w.close(); }
    File h = SD.open("/hello.txt");
    if (h) { Serial.println("hello.txt says: " + h.readStringUntil('\n')); h.close(); }
  } else {
    Serial.println("SD begin failed");
  }
  // Own PWM timer for the buzzer: tone() would share the backlight timer
  ledcAttachChannel(21, 1000, 10, 4);
  beep(880, 120);
}

void loop() {
  uint32_t now = 0;
  for (int i = 0; i < 10; i++) if (!digitalRead(btns[i].pin)) now |= 1 << i;
  uint32_t hit = now & ~was;
  for (int i = 0; i < 10; i++) if (hit >> i & 1) {
    Serial.printf("%s pressed\n", btns[i].name);
    beep(440 + 110 * i, 80);
  }
  was = now;
  if (hit & 1) { bright = min(255, bright + 50); lcd.setBrightness(bright); }
  if (hit & 2) { bright = max(5, bright - 50); lcd.setBrightness(bright); }

  if (beepEnd && (int32_t)(millis() - beepEnd) >= 0) { ledcWriteTone(21, 0); beepEnd = 0; }

  bx += vx; by += vy;
  if (bx < 8 || bx > 312) vx = -vx;
  if (by < 30 || by > 164) vy = -vy;

  fb.fillScreen(TFT_BLACK);
  for (int i = 0; i < 320; i += 8)
    fb.fillRect(i, 0, 8, 6, lcd.color888(i < 107 ? 255 : 0, i >= 107 && i < 214 ? 255 : 0, i >= 214 ? 255 : 0));
  fb.setFont(&fonts::FreeSansBold9pt7b);
  fb.setTextColor(TFT_WHITE);
  fb.drawString("HANDHELD", 8, 12);
  fb.setFont(&fonts::Font0);
  fb.setCursor(118, 12); fb.printf("%.0f fps", fps);
  fb.setCursor(118, 24); fb.printf("SD: %s", sdInfo.c_str());
  fb.setCursor(210, 12); fb.printf("boot #%u", boots);
  fb.setCursor(210, 24); fb.printf("START irq %u", irqs);
  fb.fillCircle(bx, by, 7, TFT_ORANGE);
  for (int i = 0; i < 10; i++) {
    const Btn &b = btns[i];
    bool p = now >> i & 1;
    if (p) fb.fillRoundRect(b.x, b.y, b.w, b.h, 5, TFT_GREEN);
    else fb.drawRoundRect(b.x, b.y, b.w, b.h, 5, TFT_DARKGREY);
    fb.setTextColor(p ? TFT_BLACK : TFT_WHITE);
    fb.drawCenterString(b.name, b.x + b.w / 2, b.y + b.h / 2 - 3);
  }
  fb.pushSprite(0, 0);
  if (++frames, millis() - fpsAt >= 1000) {
    fps = frames * 1000.0 / (millis() - fpsAt);
    fpsAt = millis(); frames = 0;
    static int n; if (n++ < 4) Serial.printf("fps %.1f\n", fps);
  }
}
