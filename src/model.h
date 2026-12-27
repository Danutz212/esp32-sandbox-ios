// What a project is made of: a board, the parts on the bench, and which pin each wire goes to.
// Everything is in millimetres. Included by main.cpp.
#pragma once
#include <chrono>
#include <functional>
#include <set>
#include <sstream>

enum { V33 = 100, V5, GND_, RST_, NC_, BAT_ };                       // header pins that aren't GPIOs
enum { S3, C3, ESP32, C6, H2, C5, CHIPS };

struct ChipInfo {
  const char *name, *machine, *exe; std::vector<const char *> roms; const char *file;   // file: suffix of its bootloader in assets
  int bootPin, sck, mosi, miso, sda, scl, spis; const char *starter;                     // usual bus pins; how many free SPI ports
};
static const ChipInfo CHIP[CHIPS] = {
  {"ESP32-S3", "esp32s3", "qemu-system-xtensa", {"esp32s3_rev0_rom.bin"}, "", 0, 12, 11, 13, 8, 18, 2, nullptr},
  {"ESP32-C3", "esp32c3", "qemu-system-riscv32", {"esp32c3-rom.bin"}, "-c3", 9, 4, 6, 5, 8, 9, 1, nullptr},
  {"ESP32", "esp32", "qemu-system-xtensa", {"esp32-v3-rom.bin", "esp32-v3-rom-app.bin"}, "-esp32", 0, 18, 23, 19, 21, 22, 2, nullptr},
  {"ESP32-C6", "esp32c6", "qemu-system-riscv32", {"esp32c6-rom.bin"}, "-c6", 9, 6, 7, 0, 22, 23, 1, nullptr},
  {"ESP32-H2", "esp32h2", "qemu-system-riscv32", {"esp32h2-rom.bin"}, "-h2", 9, 4, 5, 0, 12, 25, 1, nullptr},
  {"ESP32-C5", "esp32c5", "qemu-system-riscv32", {"esp32c5-rom.bin"}, "-c5", 28, 6, 7, 2, 23, 24, 1, nullptr},
};

// ---------------------------------------------------------------- boards

struct Inner { int gpio; float x, y; int dir; };                       // a hole between the header rows, and the way its wire leaves
struct Tip { float x, y, w, h; std::string t; };
struct BoardType {
  const char *id, *title; int chip; const char *art; float ax, ay, aw, ah;               // picture, from the board's own corner
  float w, h, x0, y0, x1, y1, xl, xr, py;                                                // size, outline with connectors, header columns, first pin
  std::vector<int> L, R; ImVec2 boot, rst; ImVec2 cap; ImVec2 pwr, led; int ledPin; std::vector<Tip> tips;
  std::vector<Inner> I = {}; bool mini = false; int psram = 0, octal = 0; bool ledHigh = false;
};
static const std::vector<BoardType> BOARD = {
  {"s3-devkitc-1", "ESP32-S3-DevKitC-1", S3, "s3", -.8f, -7, 27.1f, 71.7f, 25.5f, 62.9f, 0, -6.2f, 25.5f, 63.9f, 1.3f, 24.2f, 1.5f,
   {V33, V33, RST_, 4, 5, 6, 7, 15, 16, 17, 18, 8, 3, 46, 9, 10, 11, 12, 13, 14, V5, GND_}, {GND_, 43, 44, 1, 2, 42, 41, 40, 39, 38, 37, 36, 35, 0, 45, 48, 47, 21, 20, 19, GND_, GND_},
   {7.5f, 48.9f}, {18, 48.9f}, {1.1f, .75f}, {19.2f, 27.65f}, {0, 0}, -1,
   {{5.6f, 31.5f, 4, 4.5f, "RGB LED on GPIO 48 (GPIO 38 on board v1.1)"}, {4.6f, -6.2f, 16.5f, 6.4f, "Antenna"}, {4.6f, .5f, 16.5f, 18, "@"}, {9.4f, 22.9f, 8.2f, 7, "3.3 V regulator"},
    {11, 40, 5.5f, 5.5f, "USB to serial bridge for the UART port"}, {2.2f, 56.8f, 7.7f, 7.2f, "UART port: flashing and Serial (UART0)"}, {15.6f, 56.8f, 7.7f, 7.2f, "USB port: native USB on GPIO 19 and 20"}}},
  {"c3-super-mini", "ESP32-C3 Super Mini", C3, "c3", -1.5f, -3.2f, 21, 27.2f, 18, 22.5f, 0, -1.93f, 18, 22.5f, 1.38f, 16.62f, 1.51f,
   {5, 6, 7, 8, 9, 10, 20, 21}, {V5, GND_, V33, 4, 3, 2, 1, 0},
   {6.17f, 8.67f}, {11.62f, 8.67f}, {.8f, .8f}, {3, 5.02f}, {13.67f, 11.12f}, 8,
   {{12.8f, 10.5f, 1.8f, 1.3f, "Blue LED on GPIO 8, lit when the pin is low"}, {4.1f, -1.9f, 9.3f, 7.6f, "USB-C: power, flashing and USB Serial"}, {6.9f, 11.6f, 5.5f, 5.5f, "@"},
    {5.8f, 20, 6.1f, 2.1f, "Antenna"}, {3.2f, 16.6f, 3, 2.2f, "40 MHz crystal"}, {2.4f, 11.3f, 2.9f, 3, "3.3 V regulator"}}},
  {"esp32-devkitc", "ESP32-DevKitC V4", ESP32, "esp32", -.8f, -7, 29.5f, 57.2f, 27.9f, 48.2f, 0, -6, 27.9f, 49, 1.25f, 26.65f, 1.24f,
   {V33, RST_, 36, 39, 34, 35, 32, 33, 25, 26, 27, 14, 12, GND_, 13, 9, 10, 11, V5}, {GND_, 23, 22, 1, 3, 21, GND_, 19, 18, 5, 17, 16, 4, 0, 2, 15, 8, 7, 6},
   {21.9f, 44.3f}, {5.95f, 44.3f}, {.75f, 1.1f}, {6.2f, 35}, {0, 0}, -1,
   {{5, -6, 17.9f, 6.2f, "Antenna"}, {5.7f, .35f, 16.5f, 18.6f, "@"}, {9.8f, 25.6f, 8.2f, 6.5f, "3.3 V regulator"}, {11.2f, 33.1f, 5.5f, 5.5f, "USB to serial bridge"}, {9.4f, 41.5f, 9, 7.5f, "Micro USB: power, flashing and Serial (UART0)"}}},
  {"c6-devkitc-1", "ESP32-C6-DevKitC-1", C6, "c6", -.8f, -7.2f, 27, 60.2f, 25.4f, 51.6f, 0, -6.3f, 25.4f, 52.4f, 1.2f, 24.06f, 1.7f,
   {V33, RST_, 4, 5, 6, 7, 0, 1, 8, 10, 11, 2, 3, V5, GND_, NC_}, {GND_, 16, 17, 15, 23, 22, 21, 20, 19, 18, 9, GND_, 13, 12, GND_, NC_},
   {17.6f, 38.8f}, {7.7f, 38.8f}, {1.1f, .75f}, {0, 0}, {0, 0}, -1,
   {{3.75f, -6.3f, 17.9f, 6.9f, "Antenna"}, {4.5f, .7f, 16.4f, 17.4f, "@"}, {11.7f, 19.9f, 8.2f, 6.1f, "3.3 V regulator"}, {4.4f, 31.5f, 4, 4.5f, "RGB LED on GPIO 8"}, {3.4f, 21.4f, 5.4f, 2.9f, "Jumper for measuring current"},
    {12.1f, 30.5f, 5.5f, 5.5f, "USB to serial bridge for the UART port"}, {1.2f, 44.5f, 7.5f, 7.9f, "UART port: flashing and Serial (UART0)"}, {15.4f, 44.5f, 7.5f, 7.9f, "USB port: native USB on GPIO 12 and 13"}}},
  {"h2-devkitm-1", "ESP32-H2-DevKitM-1", H2, "h2", -.8f, -7.2f, 27, 57, 25.4f, 48.4f, 0, -6.3f, 25.4f, 48.8f, 1.1f, 23.96f, .95f,
   {V33, RST_, 0, 1, 2, 3, 13, 14, 4, 5, NC_, NC_, GND_, V5, GND_}, {GND_, 24, 23, 10, 11, 25, 12, 8, 22, GND_, 9, GND_, 27, 26, GND_},
   {18.2f, 33.3f}, {7.9f, 33.3f}, {1.1f, .75f}, {0, 0}, {0, 0}, -1,
   {{6, -6.3f, 13.4f, 5.6f, "Antenna"}, {6.7f, -.6f, 12, 11, "@"}, {12.3f, 14.1f, 8.2f, 6.6f, "3.3 V regulator"}, {4, 25.4f, 4, 4.5f, "RGB LED on GPIO 8"}, {4, 15.1f, 5.4f, 2.9f, "Jumper for measuring current"},
    {12.2f, 24.2f, 5.5f, 5.5f, "USB to serial bridge for the UART port"}, {1, 40.6f, 7.5f, 7.9f, "UART port: flashing and Serial (UART0)"}, {15.4f, 40.6f, 7.5f, 7.9f, "USB port: native USB on GPIO 26 and 27"}}},
  {"c5-devkitc-1", "ESP32-C5-DevKitC-1", C5, "c5", -.8f, -7.2f, 27, 62.2f, 25.4f, 53.6f, 0, -6.4f, 25.4f, 53.8f, 1.25f, 24.11f, 1.5f,
   {V33, RST_, 2, 3, 0, 1, 6, 7, 8, 9, 10, 26, 25, V5, GND_, NC_}, {GND_, 11, 12, 24, 23, 15, 27, 4, 5, NC_, 28, GND_, 14, 13, GND_, NC_},
   {17.7f, 40.9f}, {7.7f, 40.9f}, {1.1f, .75f}, {0, 0}, {0, 0}, -1,
   {{3.75f, -6.4f, 17.9f, 6.8f, "Antenna"}, {4.5f, .5f, 16.4f, 17.7f, "@"}, {11.5f, 20.4f, 8.2f, 6.4f, "3.3 V regulator"}, {4.4f, 33.5f, 4, 4.5f, "RGB LED on GPIO 27"}, {3.4f, 23.3f, 5.4f, 2.9f, "Jumper for measuring current"},
    {11.8f, 32.5f, 5.5f, 5.5f, "USB to serial bridge for the UART port"}, {1.2f, 45.7f, 7.5f, 7.9f, "UART port: flashing and Serial (UART0)"}, {15.4f, 45.7f, 7.5f, 7.9f, "USB port: native USB on GPIO 13 and 14"}}},
  {"s3-super-mini", "ESP32-S3 Super Mini", S3, "s3m", -1.5f, -3.2f, 21, 28, 18, 23.5f, 0, -1.8f, 18, 23.5f, 1.38f, 16.62f, 1.6f,
   {43, 44, 1, 2, 3, 4, 5, 6, 7}, {V5, GND_, V33, 13, 12, 11, 10, 9, 8},
   {4.95f, 9}, {13.05f, 9}, {.8f, .8f}, {0, 0}, {2.95f, 1.4f}, 48,
   {{4.4f, -1.8f, 9.1f, 8.3f, "USB-C: power, flashing and USB Serial"}, {4, 10.3f, 10, 9.9f, "@"}, {3.7f, 21.2f, 6.6f, 2, "Antenna"}, {12.9f, 16.9f, 2.2f, 2.3f, "RGB LED on GPIO 48"}, {2.5f, 0.7f, 0.9f, 1.5f, "Red LED on GPIO 48, lit when the pin is high"}, {14.6f, 0.7f, 0.9f, 1.5f, "Battery charge LED"}, {3, 10.5f, 2.2f, 3, "3.3 V regulator"}, {12.5f, 10.7f, 2.8f, 2.6f, "Battery charger"}}, {}, true, 2, 0, true},
  {"c6-super-mini", "ESP32-C6 Super Mini", C6, "c6m", -1.5f, -3.2f, 21, 30.2f, 18, 25.7f, 0, -1.8f, 18, 25.7f, 1.38f, 16.62f, 1.42f,
   {16, 17, 0, 1, 2, 3, 4, 5, 6, 7}, {V5, GND_, V33, 20, 19, 18, 15, 14, 9, 8},
   {4.95f, 9}, {13.05f, 9}, {.8f, .8f}, {0, 0}, {2.95f, 1.2f}, 15,
   {{4.5f, -1.8f, 9, 8.3f, "USB-C: power, flashing and USB Serial"}, {5.9f, 11.4f, 6.4f, 7.2f, "@"}, {4.1f, 23.4f, 6.6f, 2, "Antenna"}, {3.1f, 14.4f, 2, 2.1f, "RGB LED on GPIO 8"}, {2.5f, 0.5f, 0.9f, 1.5f, "Blue LED on GPIO 15, lit when the pin is high"}, {14.6f, 0.5f, 0.9f, 1.5f, "Battery charge LED"}, {3.2f, 10.4f, 2.3f, 3, "3.3 V regulator"}, {13.3f, 21, 1.5f, 1.5f, "GPIO 12, USB D-: used by the USB port"}, {13.3f, 23.5f, 1.5f, 1.5f, "GPIO 13, USB D+: used by the USB port"}}, {{23, 3.285f, 20.05f, 2}, {21, 11.54f, 18.95f, 2}, {22, 10.27f, 20.75f, 2}}, true, 0, 0, true},
  {"h2-super-mini", "ESP32-H2 Super Mini", H2, "h2m", -1.5f, -3.2f, 21, 28, 18, 23.5f, 0, -1.8f, 18, 23.5f, 1.38f, 16.62f, 1.4f,
   {24, 23, 0, 1, 2, 3, 4, 5, 8}, {V5, GND_, V33, 14, 13, 12, 11, 10, 9},
   {4.7f, 8.8f}, {13.5f, 8.8f}, {.8f, .8f}, {0, 0}, {2.95f, 1.2f}, 13,
   {{4.6f, -1.8f, 9, 8.3f, "USB-C: power, flashing and USB Serial"}, {6.7f, 11.3f, 4.8f, 4.8f, "@"}, {6.3f, 20.9f, 6.6f, 2, "Antenna"}, {8.1f, 8, 2, 1.8f, "RGB LED on GPIO 8"}, {2.5f, 0.5f, 0.9f, 1.5f, "Blue LED on GPIO 13, lit when the pin is high"}, {14.6f, 0.5f, 0.9f, 1.5f, "Battery charge LED"}, {2.9f, 13.1f, 2.3f, 3, "3.3 V regulator"}, {3, 10.6f, 2.3f, 2, "Crystal"}, {2.8f, 18.9f, 1.5f, 1.5f, "GPIO 26, USB D-: used by the USB port"}, {2.8f, 21.4f, 1.5f, 1.5f, "GPIO 27, USB D+: used by the USB port"}}, {{25, 8.365f, 18.7f, 2}, {22, 10.27f, 18.7f, 2}}, true, 0, 0, true},
  {"c5-mini", "ESP32-C5 Mini", C5, "c5m", -1.5f, -3.2f, 21, 32.4f, 18, 27.9f, 0, -1.8f, 18, 27.9f, 1.38f, 16.62f, 1.95f,
   {5, 6, 7, 8, 9, 10, 12, 11, 15}, {V5, GND_, V33, RST_, 4, 3, 2, 1, 0},
   {6.6f, 9.1f}, {11.8f, 9.1f}, {.8f, .8f}, {3.5f, 5.2f}, {3.5f, 7.5f}, 23,
   {{4.7f, -1.8f, 9, 8.3f, "USB-C: power, flashing and USB Serial"}, {5, 11.4f, 8, 8, "@"}, {6.9f, 24.5f, 8.9f, 2.5f, "Antenna"}, {2.5f, 24.3f, 2.6f, 2.6f, "Connector for an external antenna"}, {3, 6.7f, 1, 1.6f, "LED on GPIO 23, lit when the pin is high here\nNot confirmed: the real board may be the other way round"}, {2.9f, 10.3f, 2.8f, 3, "3.3 V regulator"}, {11.4f, 20.6f, 2.4f, 2, "Crystal"}}, {}, true, 0, 0, true},
  {"tinypico", "ESP32 TinyPICO", ESP32, "pico", -1.5f, -3.2f, 21, 36.5f, 18, 32, 0, -1.8f, 18, 32, 1.38f, 16.62f, 1.6f,
   {23, 19, 18, 5, 22, 21, 32, 33, RST_, GND_}, {BAT_, GND_, V5, V33, 4, 14, 15, 27, 26, 25},
   {-90, -90}, {-90, -90}, {.8f, .8f}, {3.3f, 7.2f}, {0, 0}, -1,
   {{4.5f, -1.8f, 9, 8.3f, "USB-C: power, flashing and Serial (UART0)"}, {5.4f, 14.3f, 9.4f, 9.4f, "@"}, {3.3f, 10.3f, 5.2f, 5.2f, "USB to serial bridge"}, {1.2f, 26.5f, 15.6f, 5.1f, "Antenna"}, {13, 22.6f, 2, 2, "RGB LED on GPIO 2 (data) and 12 (clock)\nGPIO 13 low switches its power on"}, {11.2f, 8, 2.8f, 2.6f, "3.3 V regulator"}}, {}, true, 4, 0, false},
};
static int miniOf(int chip) { for (size_t i = 0; i < BOARD.size(); i++) if (BOARD[i].chip == chip && (BOARD[i].mini || chip == C3)) return (int)i; return 0; }
static int boardOf(int chip) { for (size_t i = 0; i < BOARD.size(); i++) if (BOARD[i].chip == chip) return (int)i; return 0; }

// ----------------------------------------------------------------- parts

enum { P_BUTTON, P_LCD, P_OLED, P_SD, P_BUZZER, P_OLED13, P_OLED91, P_LCD096, P_LCD114, P_LCD13, P_LCD154, P_LCD18, P_LCD19, P_LCD24, P_LCD24T, P_LCD28, P_LCD28T, P_LED, P_POT, P_JOY, P_ENC, P_STRIP, P_IRRX, P_IRTX, P_BAT, P_AMP, P_RES, P_TYPES };
static bool isOled(int t) { return t == P_OLED || t == P_OLED13 || t == P_OLED91; }   // the bench holds one OLED and one colour screen, of any size
static bool isLcd(int t) { return t == P_LCD || (t >= P_LCD096 && t <= P_LCD28T); }
static bool sameKind(int a, int b) { return a == b || (isOled(a) && isOled(b)) || (isLcd(a) && isLcd(b)); }
struct ScreenInfo { const char *chip; int ctl, gw, gh, mx, my; float cx, cy, w, h; bool touch; };   // controller, its memory, how the glass is mounted, where the picture is
#include "screens_info.inc"
enum { K_GND = -1, K_V33 = -2, K_NC = -3, K_V5 = -4, K_RA = -5, K_RB = -6 };   // the last two are the legs of a resistor
                                       // pads that aren't signals
enum { B_NONE, B_SCK, B_MOSI, B_MISO };                                // signals that parts on one SPI bus share
struct Sig { const char *name, *macro, *prop; ImU32 col; int bus; bool out; bool adc = false; };   // out: the ESP32 drives it; adc: a voltage to measure
struct PadDef { const char *name; int kind; float x, y; int dir; };                      // kind: signal number or K_xx; dir: way out, 0 right 1 left 2 down 3 up
struct PartType {
  const char *id, *title; bool single; float x0, y0, x1, y1, px, py;                     // outline, and the point it turns around and snaps by
  std::vector<Sig> sig; std::vector<PadDef> pad; std::map<std::string, int> v;
};
static const ImU32 cYEL = IM_COL32(240, 196, 60, 255), cORA = IM_COL32(236, 132, 52, 255), cGRN = IM_COL32(90, 176, 96, 255), cBLU = IM_COL32(72, 148, 214, 255), cRED = IM_COL32(220, 78, 74, 255), cPUR = IM_COL32(176, 120, 206, 255), cWHI = IM_COL32(214, 214, 210, 255);
static const std::vector<PartType> PART = {
  {"button", "Button", false, -.3f, -.3f, 6.3f, 6.3f, 3, 3, {{"", "", nullptr, cYEL, B_NONE, false}}, {{"", 0, 6.55f, .95f, 0}, {"ground side", K_GND, -.55f, 5.05f, 1}}, {}},
  {"lcd", "1.47\" screen", true, 0, 0, 47.2f, 25.4f, 42.5f, 1.27f,
   {{"SCL", "LCD_SCK", "lcd_sck", cYEL, B_SCK, true}, {"SDA", "LCD_MOSI", "lcd_mosi", cBLU, B_MOSI, true}, {"CS", "LCD_CS", "lcd_cs", cORA, B_NONE, true}, {"D/C", "LCD_DC", "lcd_dc", cGRN, B_NONE, true}, {"RESET", "LCD_RST", "lcd_rst", cWHI, B_NONE, true}, {"LEDK", "LCD_BL", "lcd_bl", cPUR, B_NONE, true}},
   {{"GND, ground", K_GND, 42.5f, 1.27f, 0}, {"VCC, 3.3 V supply", K_V33, 42.5f, 3.81f, 0}, {"", 0, 42.5f, 6.35f, 0}, {"", 1, 42.5f, 8.89f, 0}, {"", 2, 42.5f, 11.43f, 0}, {"", 3, 42.5f, 13.97f, 0}, {"", 4, 42.5f, 16.51f, 0},
    {"LEDA, 3.3 V through the 15 ohm resistor", K_V33, 47.9f, 19.05f, 0}, {"", 5, 45.6f, 20.955f, 0}, {"LEDK, to ground through the transistor", K_GND, 45.6f, 22.225f, 0}, {"SDO, not connected", K_NC, 42.5f, 24.13f, 0}},
   {{"width", 172}, {"height", 320}, {"xoff", 34}, {"yoff", 0}, {"bgr", 0}, {"invert", 0}, {"bl_active_low", 0}, {"turn", 1}}},
  {"oled", "0.96\" OLED", true, 0, 0, 27.3f, 27.8f, 9.84f, 1.5f,
   {{"SDA", "OLED_SDA", "oled_sda", cBLU, B_NONE, true}, {"SCL", "OLED_SCL", "oled_scl", cYEL, B_NONE, true}},
   {{"GND, ground", K_GND, 9.84f, 1.5f, 3}, {"VCC, 3.3 V supply", K_V33, 12.38f, 1.5f, 3}, {"", 1, 14.92f, 1.5f, 3}, {"", 0, 17.46f, 1.5f, 3}}, {{"oled_addr", 0x3C}, {"color", 0}, {"turn", 0}}},
  {"sd", "microSD", true, 0, 0, 22.8f, 18, 1.5f, 2.65f,
   {{"SCK", "SD_SCK", "sd_sck", cYEL, B_SCK, true}, {"MOSI", "SD_MOSI", "sd_mosi", cBLU, B_MOSI, true}, {"MISO", "SD_MISO", "sd_miso", cGRN, B_MISO, false}, {"CS", "SD_CS", "sd_cs", cORA, B_NONE, true}},
   {{"3V3, 3.3 V supply", K_V33, 1.5f, 2.65f, 1}, {"", 3, 1.5f, 5.19f, 1}, {"", 1, 1.5f, 7.73f, 1}, {"", 0, 1.5f, 10.27f, 1}, {"", 2, 1.5f, 12.81f, 1}, {"GND, ground", K_GND, 1.5f, 15.35f, 1}}, {{"card", 1}}},
  {"buzzer", "Buzzer", true, 0, 0, 12, 12, 6, 6, {{"+", "BUZZER", "buzzer", cRED, B_NONE, true}}, {{"", 0, 2.2f, 6, 1}, {"-, ground", K_GND, 9.8f, 6, 0}}, {{"active", 0}}},
  {"oled13", "1.3\" OLED", true, 0, 0, 35.4f, 33.5f, 13.89f, 1.5f,
   {{"SDA", "OLED_SDA", "oled_sda", cBLU, B_NONE, true}, {"SCL", "OLED_SCL", "oled_scl", cYEL, B_NONE, true}},
   {{"GND, ground", K_GND, 13.89f, 1.5f, 3}, {"VCC, 3.3 V supply", K_V33, 16.43f, 1.5f, 3}, {"", 1, 18.97f, 1.5f, 3}, {"", 0, 21.51f, 1.5f, 3}}, {{"oled_addr", 0x3C}, {"color", 0}, {"turn", 0}}},
  {"oled91", "0.91\" OLED", true, 0, 0, 38, 12, 1.45f, 2.19f,
   {{"SDA", "OLED_SDA", "oled_sda", cBLU, B_NONE, true}, {"SCL", "OLED_SCL", "oled_scl", cYEL, B_NONE, true}},
   {{"GND, ground", K_GND, 1.45f, 2.19f, 1}, {"VCC, 3.3 V supply", K_V33, 1.45f, 4.73f, 1}, {"", 1, 1.45f, 7.27f, 1}, {"", 0, 1.45f, 9.81f, 1}}, {{"oled_addr", 0x3C}, {"color", 0}, {"turn", 0}}},
#include "screens_parts.inc"
  {"led", "LED", false, 0, -7.8f, 10.16f, 3.6f, 0, 3, {{"", "", nullptr, cYEL, B_NONE, true}}, {{"", 0, 0, 3, 1}, {"cathode, ground", K_GND, 10.16f, 3, 0}}, {{"color", 0}}},
  {"pot", "Potentiometer", false, 0, 0, 17, 24.8f, 8.5f, 24.8f, {{"", "", nullptr, cGRN, B_NONE, false, true}}, {{"ground", K_GND, 3.5f, 24.8f, 2}, {"", 0, 8.5f, 24.8f, 2}, {"3.3 V supply", K_V33, 13.5f, 24.8f, 2}}, {{"level", 500}}},
  {"joystick", "Joystick", false, 0, 0, 34, 26, 1.6f, 7.62f,
   {{"VRx", "X", nullptr, cGRN, B_NONE, false, true}, {"VRy", "Y", nullptr, cBLU, B_NONE, false, true}, {"SW", "SW", nullptr, cYEL, B_NONE, false}},
   {{"GND, ground", K_GND, 1.6f, 7.62f, 1}, {"+5V, wired to 3.3 V so the outputs suit the ESP32", K_V33, 1.6f, 10.16f, 1}, {"", 0, 1.6f, 12.7f, 1}, {"", 1, 1.6f, 15.24f, 1}, {"", 2, 1.6f, 17.78f, 1}}, {}},
  {"encoder", "Rotary encoder", false, 0, 0, 26.2f, 18.63f, 23.5f, 2.12f,
   {{"CLK", "CLK", nullptr, cYEL, B_NONE, false}, {"DT", "DT", nullptr, cBLU, B_NONE, false}, {"SW", "SW", nullptr, cGRN, B_NONE, false}},
   {{"", 0, 23.5f, 2.12f, 0}, {"", 1, 23.5f, 4.66f, 0}, {"", 2, 23.5f, 7.2f, 0}, {"+, 3.3 V supply", K_V33, 23.5f, 9.74f, 0}, {"GND, ground", K_GND, 23.5f, 12.28f, 0}}, {}},
  {"strip", "LED strip (WS2812)", false, 0, 0, 90, 10, 1.6f, 2.46f, {{"DIN", "", nullptr, cGRN, B_NONE, true}}, {{"5V, supply", K_V5, 1.6f, 2.46f, 1}, {"", 0, 1.6f, 5, 1}, {"GND, ground", K_GND, 1.6f, 7.54f, 1}}, {{"count", 8}, {"shape", 0}, {"order", 0}}},
  {"ir_receiver", "IR receiver", true, 0, 0, 7.6f, 30, 3.8f, 30, {{"OUT", "IR_RX", "ir_rx", cYEL, B_NONE, false}}, {{"", 0, 1.26f, 30, 2}, {"GND, ground", K_GND, 3.8f, 30, 2}, {"VCC, 3.3 V supply", K_V33, 6.34f, 30, 2}}, {{"addr", 0}}},
  {"ir_led", "IR transmitter", true, 0, -7.8f, 10.16f, 3.6f, 0, 3, {{"LED", "IR_TX", "ir_tx", cPUR, B_NONE, true}}, {{"", 0, 0, 3, 1}, {"cathode, ground", K_GND, 10.16f, 3, 0}}, {}},
  {"battery", "Battery and charger", true, -1.6f, 0, 83, 34, 25.1f, 5, {{"BAT", "BAT_ADC", nullptr, cGRN, B_NONE, false, true}, {"CHG", "BAT_CHG", nullptr, cYEL, B_NONE, false}},
   {{"OUT+, feeds the board's 5 V pin", K_V5, 25.1f, 5, 3}, {"OUT-, ground", K_GND, 25.1f, 24.15f, 2}, {"ground end of the two 100k resistors", K_GND, 22.6f, 1.5f, 3}, {"", 0, 13, 2.6f, 3}, {"", 1, 8.4f, 8.9f, 3}}, {{"level", 80}, {"charging", 0}}},
  {"speaker", "Speaker with I2S amp", true, 0, -9, 50, 19.1f, 1.23f, 16.5f, {{"LRC", "I2S_LRC", "i2s_ws", cYEL, B_NONE, true}, {"BCLK", "I2S_BCLK", "i2s_bck", cORA, B_NONE, true}, {"DIN", "I2S_DIN", "i2s_din", cBLU, B_NONE, true}, {"SD", "AMP_SD", "i2s_sd", cPUR, B_NONE, true}},
   {{"", 0, 1.23f, 16.5f, 2}, {"", 1, 3.77f, 16.5f, 2}, {"", 2, 6.31f, 16.5f, 2}, {"GAIN, left open: 9 dB", K_NC, 8.85f, 16.5f, 2}, {"", 3, 11.39f, 16.5f, 2}, {"GND, ground", K_GND, 13.93f, 16.5f, 2}, {"Vin, 5 V supply", K_V5, 16.47f, 16.5f, 2}}, {}},
  {"resistor", "Resistor", false, 0, 0, 12.7f, 2.6f, 0, 1.3f, {}, {{"", K_RA, 0, 1.3f, 1}, {"", K_RB, 12.7f, 1.3f, 0}}, {{"ohm", 220}, {"job", 0}}},   // job: 0 in line, 1 pull-up, 2 pull-down
};
static bool soft(int type) { for (auto &s : PART[type].sig) if (s.prop) return false; return true; }   // can be rewired while the firmware runs
static const ScreenInfo &screenInfo(int type) { static const ScreenInfo std147 = {"ST7789", 0, 240, 320, 0, 0, 19.2f, 12.68f, 32.4f, 17.45f, false}; auto i = SCREEN.find(PART[type].id); return i == SCREEN.end() ? std147 : i->second; }
static int sigBy(int type, const char *prop) { auto &s = PART[type].sig; for (size_t i = 0; i < s.size(); i++) if (s[i].prop && !strcmp(s[i].prop, prop)) return (int)i; return -1; }

struct Part {
  int type = 0; float x = 0, y = 0; int rot = 0; std::string name, key; std::vector<int> pin; std::map<std::string, int> v; int uid = 0;
  bool mouse = false, latch = false, keyb = false; int sent = -1;                        // buttons: held how, and the GPIO now pulled low
  float jx = 0, jy = 0; int turned = 0; bool sw = false; int swSent = -1; float hot = 0; int on = 0, onSig = 0;
  std::map<int, std::vector<ImVec2>> bend; std::map<int, int> col, tap;   // tap: the header pin chosen by hand for a pad, where the board has several of a kind
                        // of the wire at each pad: bends made by hand, on the bench, and its colour
  // on: the part a resistor belongs to; joystick position, encoder clicks, their button
  bool down() const { return mouse || latch || keyb; }
  const PartType &t() const { return PART[type]; }
};
static ImVec2 turn(ImVec2 p, int r) { switch (r & 3) { case 1: return {-p.y, p.x}; case 2: return {-p.x, -p.y}; case 3: return {p.y, -p.x}; } return p; }
static int turnDir(int d, int r) { static const int cw[4] = {2, 3, 1, 0}; for (r &= 3; r > 0; r--) d = cw[d]; return d; }
struct Box { float x0, y0, x1, y1; bool hits(const Box &b, float m = 0) const { return x0 < b.x1 + m && b.x0 < x1 + m && y0 < b.y1 + m && b.y0 < y1 + m; } };

struct Project {
  std::string name = "New project", bin; int board = 0; float x = 0, y = 0; int rot = 0;   // where the board is: its first left header pin
  std::vector<Part> parts;
  std::map<std::string, int> v = {{"psram_mb", 0}, {"psram_octal", 0}, {"volume", 25}, {"auto_reload", 1}, {"view", 1}, {"signals", 1}, {"internet", 1}, {"stamp", 1}};
  bool uneven = false;                                         // saved before parts lined up with the board's pins
  bool small = false;                                          // saved before parts had their real sizes
  bool old = false;                                            // saved when LEDs still had their resistor built in
  const BoardType &b() const { return BOARD[board]; }
  const ChipInfo &chip() const { return CHIP[b().chip]; }
};
static Project g_p; static fs::path g_dir;                     // the open project and its folder
static int g_uid = 1;
static bool g_dirty = false;                                   // wiring the running firmware doesn't have yet

// Bench position of a point on a part, or on the board
static ImVec2 at(const Part &p, float x, float y) { ImVec2 q = turn({x - p.t().px, y - p.t().py}, p.rot); return {p.x + q.x, p.y + q.y}; }
static ImVec2 atB(float x, float y) { auto &b = g_p.b(); ImVec2 q = turn({x - b.xl, y - b.py}, g_p.rot); return {g_p.x + q.x, g_p.y + q.y}; }
static Box boxOf(ImVec2 a, ImVec2 b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y)}; }
// LED strips come in any length: a straight strip, a ring, or a panel eight wide
static const float LEDP = 6.94f, LEDQ = 8.12f, LEADS = 9;           // pitch on a strip, on a panel, and the cable of a ring or panel
static float ringR(int n) { return std::max(9.f, n * 7.6f / 6.2832f); }
static ImVec2 ledAt(const Part &p, int i) {                    // centre of LED i on the part
  int n = p.v.at("count"); if (p.v.at("shape") == 1) { float r = ringR(n), a = i * 6.2832f / n - 1.5708f; return {LEADS + r + 3.4f + r * cosf(a), 5 + r * sinf(a)}; }
  if (p.v.at("shape") == 2) return {LEADS + LEDQ * (i % 8 + .5f), LEDQ * (i / 8 + .5f)};
  return {5.2f + LEDP * (i + .5f), 6.6f};
}
static Box own(const Part &p) {
  auto &t = p.t(); if (p.type != P_STRIP) return {t.x0, t.y0, t.x1, t.y1};
  int n = p.v.at("count"); if (p.v.at("shape") == 1) { float r = ringR(n) + 3.4f; return {0, 5 - r, LEADS + 2 * r, 5 + r}; }
  if (p.v.at("shape") == 2) return {0, 0, LEADS + LEDQ * 8, std::max(10.f, LEDQ * ((n + 7) / 8))};
  return {0, 0, 5.2f + LEDP * n + .6f, 10.2f};
}
static Box body(const Part &p) { Box o = own(p); return boxOf(at(p, o.x0, o.y0), at(p, o.x1, o.y1)); }
static Box bodyB() { auto &b = g_p.b(); return boxOf(atB(b.x0, b.y0), atB(b.x1, b.y1)); }
static float snap(float v) { return std::round(v / 1.27f) * 1.27f; }

// How far up or down a part has to go for its pins to be level with the board's, so that wires between them run straight
static float level(const Part &p) {
  if (g_p.rot & 1) return 0;
  std::map<int, std::pair<int, float>> n; for (auto &d : p.t().pad) if (d.kind != K_NC && turnDir(d.dir, p.rot) < 2) { float o = std::remainder(at(p, d.x, d.y).y - g_p.y, 2.54f); auto &e = n[(int)std::lround(o * 10)]; e.first += d.kind >= 0 ? 10 : 1; e.second = o; }
  int best = 0; float r = 0; for (auto &[k, e] : n) if (e.first > best) { best = e.first; r = -e.second; } return r;
}
static void levelAll(Project &q) { std::swap(g_p, q); for (auto &p : g_p.parts) p.y += level(p); std::swap(g_p, q); }
static void ramOf(Project &p) { auto &b = p.b(); bool kit = b.chip == S3 && !b.mini; p.v["psram_mb"] = kit ? 8 : b.psram; p.v["psram_octal"] = kit; }

struct HPin { int gpio, side, i; ImVec2 p; int dir; };
// What the board has printed at a pin when that isn't the GPIO number
static const char *printed(int g) {
  auto &b = g_p.b(); int c = b.chip;
  if (c == ESP32 && !b.mini) switch (g) { case 1: return "TX"; case 3: return "RX"; case 36: return "VP"; case 39: return "VN"; case 6: return "CLK"; case 7: return "D0"; case 8: return "D1"; case 9: return "D2"; case 10: return "D3"; case 11: return "CMD"; }
  static const std::map<int, std::pair<int, int>> uart = {{S3, {43, 44}}, {C6, {16, 17}}, {H2, {24, 23}}, {C5, {11, 12}}};
  if (auto i = uart.find(c); i != uart.end()) { if (g == i->second.first) return "TX"; if (g == i->second.second) return "RX"; }
  if (g == RST_) return c == ESP32 && !b.mini ? "EN" : "RST"; if (g == V33) return b.mini && c == C3 ? "3.3" : "3V3"; if (g == GND_) return b.mini && c != C3 ? "GND" : c == ESP32 ? "GND" : "G"; if (g == V5) return "5V"; if (g == BAT_) return "BAT";
  return nullptr;
}
static std::string pinName(int g) { auto t = printed(g); return std::to_string(g) + (t ? std::string(" (") + t + ")" : ""); }
// Any header pin by name: "GPIO 36 (VP)", "Reset (EN)", "GND (G)"
static std::string pinAt(int g) {
  if (g < 49) return "GPIO " + pinName(g);
  std::string n = g == V33 ? "3V3" : g == V5 ? "5V" : g == GND_ ? "GND" : g == RST_ ? "Reset" : g == BAT_ ? "BAT" : "Not connected"; auto t = printed(g); return t && n != t ? n + " (" + t + ")" : n;
}
static int railG(int g) { return g == V33 ? 0 : g == GND_ ? 1 : g == V5 ? 2 : g == BAT_ ? 3 : -1; }   // which supply a header pin belongs to
static const std::pair<int, const char *> SPECIAL[] = {{RST_, "EN"}, {V33, "3V3"}, {V5, "5V"}, {GND_, "GND"}, {BAT_, "BAT"}};   // pins that aren't GPIOs but take a wire, and what project files call them
static std::vector<HPin> headers() {
  std::vector<HPin> r; auto &b = g_p.b();
  for (int s = 0; s < 2; s++) { auto &l = s ? b.R : b.L; for (size_t i = 0; i < l.size(); i++) r.push_back({l[i], s, (int)i, atB(s ? b.xr : b.xl, b.py + 2.54f * i), turnDir(s ? 0 : 1, g_p.rot)}); }
  for (size_t i = 0; i < b.I.size(); i++) r.push_back({b.I[i].gpio, b.I[i].x > b.w / 2, (int)i, atB(b.I[i].x, b.I[i].y), turnDir(b.I[i].dir, g_p.rot)});
  return r;
}
static bool onBoard(int g) { if (g < 0 || g == NC_) return false; for (int x : g_p.b().L) if (x == g) return true; for (int x : g_p.b().R) if (x == g) return true; for (auto &x : g_p.b().I) if (x.gpio == g) return true; return false; }

// ----------------------------------------------------------------- names

static std::string sigTitle(const Part &p, int s) {
  if (p.type == P_BUTTON) return p.name + " button";
  if (!p.t().single) return p.t().sig.size() > 1 ? p.name + " " + p.t().sig[s].name : p.name;
  if (p.type == P_IRRX) return "IR receiver"; if (p.type == P_IRTX) return "IR transmitter"; if (p.type == P_BAT) return s ? "Charging signal" : "Battery level"; if (p.type == P_AMP) return std::string("Speaker ") + p.t().sig[s].name;
  std::string n = p.t().sig[s].name; if (isLcd(p.type)) return (n[0] == 'T' && n[1] == '_' ? "Touch " + n.substr(2) : "Screen " + n);
  return (isOled(p.type) ? "OLED " : p.type == P_SD ? "microSD " : "Buzzer ") + n;
}
static std::string macroOf(const Part &p, int s) {
  if (p.t().single) return p.t().sig[s].macro;
  std::string m = p.type == P_BUTTON ? "BTN_" : ""; for (char c : p.name) m += isalnum((unsigned char)c) ? (char)toupper(c) : '_'; if (p.t().sig.size() > 1) m += std::string("_") + p.t().sig[s].macro; return m;
}
static ImU32 colOf(const Part &p, int s) {
  if (p.type == P_LED) { static const ImU32 k[] = {cRED, cGRN, cYEL, cBLU, cWHI, cORA}; return k[p.v.at("color") % 6]; }
  if (p.type != P_BUTTON) return p.t().sig[s].col;
  static const std::pair<const char *, ImU32> c[] = {{"UP", cYEL}, {"DOWN", cORA}, {"LEFT", cGRN}, {"RIGHT", cBLU}, {"OK", cWHI}, {"A", cRED}, {"B", cYEL}, {"X", cBLU}, {"Y", cGRN}, {"SELECT", cPUR}, {"START", cWHI}};
  for (auto &[n, k] : c) if (p.name == n) return k;
  static const ImU32 r[] = {cYEL, cORA, cGRN, cBLU, cPUR, cWHI}; return r[p.uid % 6];
}
// Colours of jumper wires that a wire can be given by hand
static const std::pair<const char *, ImU32> WIRE[] = {{"Red", IM_COL32(214, 58, 52, 255)}, {"Orange", IM_COL32(236, 132, 52, 255)}, {"Yellow", IM_COL32(240, 196, 60, 255)}, {"Green", IM_COL32(74, 164, 86, 255)}, {"Blue", IM_COL32(62, 134, 208, 255)}, {"Purple", IM_COL32(158, 98, 196, 255)}, {"Pink", IM_COL32(232, 130, 170, 255)}, {"Brown", IM_COL32(136, 88, 52, 255)}, {"Grey", IM_COL32(146, 150, 156, 255)}, {"White", IM_COL32(236, 236, 232, 255)}, {"Black", IM_COL32(48, 50, 56, 255)}};
static const int NWIRE = 11;
static ImU32 wireCol(const Part &p, int pad, ImU32 own) { auto i = p.col.find(pad); return i == p.col.end() ? own : WIRE[i->second].second; }
struct Ref { int part = -1, sig = 0; bool ok() const { return part >= 0; } bool operator==(const Ref &o) const { return part == o.part && sig == o.sig; } };
static std::vector<Ref> refs() { std::vector<Ref> r; for (size_t i = 0; i < g_p.parts.size(); i++) for (size_t s = 0; s < g_p.parts[i].pin.size(); s++) r.push_back({(int)i, (int)s}); return r; }
static int &pinOf(Ref r) { return g_p.parts[r.part].pin[r.sig]; }
static std::string title(Ref r) { return sigTitle(g_p.parts[r.part], r.sig); }
static const Sig &sigOf(Ref r) { return g_p.parts[r.part].t().sig[r.sig]; }
static std::vector<Ref> usersOf(int gpio) { std::vector<Ref> v; if (gpio >= 0) for (auto r : refs()) if (pinOf(r) == gpio) v.push_back(r); return v; }
static bool canShare(Ref a, Ref b) { return !(a == b) && sigOf(a).bus && sigOf(a).bus == sigOf(b).bus; }
// A resistor has no pin of its own: it belongs to a signal of another part, and that part's wire goes through it
static void unbend(Ref r) { if (r.ok()) { auto &p = g_p.parts[r.part]; for (size_t i = 0; i < p.t().pad.size(); i++) if (p.t().pad[i].kind == r.sig) p.bend.erase((int)i); } }   // a wire that goes somewhere else starts straight
static Ref targetOf(const Part &r) { if (r.type == P_RES && r.on) for (size_t i = 0; i < g_p.parts.size(); i++) if (g_p.parts[i].uid == r.on && r.onSig < (int)g_p.parts[i].pin.size()) return {(int)i, r.onSig}; return {}; }
static int inLine(Ref t) { if (t.ok()) for (size_t i = 0; i < g_p.parts.size(); i++) if (g_p.parts[i].type == P_RES && !g_p.parts[i].v.at("job") && targetOf(g_p.parts[i]) == t) return (int)i; return -1; }
static int pulled(Ref t) { if (t.ok()) for (auto &p : g_p.parts) if (p.type == P_RES && p.v.at("job") && targetOf(p) == t) return p.v.at("job"); return 0; }
static Ref padRef(int part, int pad) {                         // the signal on a pad
  auto &p = g_p.parts[part]; int k = p.t().pad[pad].kind; if (k >= 0) return {part, k};
  return k == K_RA || (k == K_RB && !p.v.at("job")) ? targetOf(p) : Ref{};
}
static std::string ohms(int r) { char b[24]; if (r >= 1000000) snprintf(b, sizeof b, "%.3g M\u03a9", r / 1e6); else if (r >= 1000) snprintf(b, sizeof b, "%.3g k\u03a9", r / 1e3); else snprintf(b, sizeof b, "%d \u03a9", r); return b; }
static bool isLed(int t) { return t == P_LED || t == P_IRTX; }
static float ledMa(const Part &p, int ohm) { static const float vf[] = {1.9f, 2.1f, 2.0f, 3.0f, 3.0f, 2.0f}; return (3.3f - (p.type == P_IRTX ? 1.2f : vf[p.v.at("color") % 6])) * 1000 / std::max(1, ohm); }   // at 3.3 V, roughly
static void faceIt(Part &p) {                                  // which way round it goes makes no difference, so turn the leg that belongs there to the part
  Ref t = targetOf(p); if (!t.ok()) return;
  auto &q = g_p.parts[t.part]; for (auto &d : q.t().pad) if (d.kind == t.sig) {
    ImVec2 c = at(q, d.x, d.y), a = at(p, 0, 1.3f), b = at(p, 12.7f, 1.3f); float da = hypotf(a.x - c.x, a.y - c.y), db = hypotf(b.x - c.x, b.y - c.y);
    if (p.v.at("job") ? db < da - .1f : da < db - .1f) { p.x = b.x; p.y = b.y; p.rot ^= 2; }
  }
}
static void attach(int r, Ref t, int job) {
  if (t.ok() && !job) if (int o = inLine(t); o >= 0 && o != r) g_p.parts[o].on = 0;
  unbend(targetOf(g_p.parts[r])); unbend(t); g_p.parts[r].bend.clear();
  auto &p = g_p.parts[r]; p.on = t.ok() ? g_p.parts[t.part].uid : 0; p.onSig = t.ok() ? t.sig : 0; p.v["job"] = job; faceIt(p);
}
static Part *find(int type) { for (auto &p : g_p.parts) if (sameKind(p.type, type)) return &p; return nullptr; }

// ------------------------------------------------------- saving and undo

static std::string pack(const Project &p) {
  std::ostringstream o; o << "# Esp32 Sandbox project. Positions are in mm; pins are GPIO numbers or EN, 3V3, 5V, GND, BAT; -1 means not connected.\n[project]\nformat=4\nname=" << p.name << "\nboard=" << p.b().id << "\nat=" << p.x << " " << p.y << " " << p.rot << "\nbin=" << p.bin << "\n";
  for (auto &[k, x] : p.v) o << k << "=" << x << "\n";
  for (auto &q : p.parts) {
    o << "[" << q.t().id << "]\nat=" << q.x << " " << q.y << " " << q.rot << "\n";
    if (!q.t().single) o << "name=" << q.name << "\n"; if (q.type == P_BUTTON) o << "key=" << q.key << "\n";
    if (q.type == P_RES) { for (size_t i = 0; i < p.parts.size(); i++) if (q.on && p.parts[i].uid == q.on) o << "to=" << i << " " << q.onSig << "\n"; }
    else o << "pins="; for (size_t i = 0; i < q.pin.size(); i++) { o << (i ? " " : ""); const char *n = nullptr; for (auto &f : SPECIAL) if (f.first == q.pin[i]) n = f.second; if (n) o << n; else o << q.pin[i]; } if (q.type != P_RES) o << "\n";
    for (auto &[k, x] : q.v) o << k << "=" << x << "\n";
    for (auto &[k, b] : q.bend) if (!b.empty()) { o << "bend=" << k; for (auto &e : b) o << " " << e.x << " " << e.y; o << "\n"; }
    for (auto &[k, h] : q.tap) o << "tap=" << k << " " << h << "\n";
    for (auto &[k, c] : q.col) o << "wire=" << k << " " << c << "\n";
  }
  return o.str();
}
static Part makePart(int type) { Part p; p.type = type; p.pin.assign(PART[type].sig.size(), -1); p.v = PART[type].v; p.uid = g_uid++; return p; }
static bool unpack(const std::string &s, Project &p) {
  std::istringstream in(s); std::string l; int sec = -1; bool seen = false;               // -1 outside, 0 project, 1 part
  p = Project(); p.old = true; std::vector<std::array<int, 3>> to;
  while (std::getline(in, l)) {
    if (!l.empty() && l.back() == '\r') l.pop_back();
    if (l.empty() || l[0] == '#') continue;
    if (l[0] == '[') {
      std::string t = l.substr(1, l.find(']') - 1); sec = -1;
      if (t == "project") { sec = 0; seen = true; }
      else for (int i = 0; i < P_TYPES; i++) if (t == PART[i].id) { p.parts.push_back(makePart(i)); sec = 1; }
      continue;
    }
    auto e = l.find('='); if (e == std::string::npos || sec < 0) continue;
    std::string k = l.substr(0, e), x = l.substr(e + 1); std::istringstream a(x);
    if (k == "at") { float px = 0, py = 0; int r = 0; a >> px >> py >> r; if (!std::isfinite(px) || !std::isfinite(py)) px = py = 0; px = std::clamp(px, -2000.f, 2000.f); py = std::clamp(py, -2000.f, 2000.f); if (sec) { auto &q = p.parts.back(); q.x = px; q.y = py; q.rot = r & 3; } else { p.x = px; p.y = py; p.rot = r & 3; } continue; }
    if (sec == 0) {
      if (k == "name") p.name = x; else if (k == "format") { p.old = false; p.small = atoi(x.c_str()) < 3; p.uneven = atoi(x.c_str()) < 4; } else if (k == "bin") p.bin = x;
      else if (k == "board") { for (size_t i = 0; i < BOARD.size(); i++) if (x == BOARD[i].id) p.board = (int)i; }
      else if (p.v.count(k)) p.v[k] = atoi(x.c_str());
    } else {
      auto &q = p.parts.back();
      if (k == "name") q.name = x; else if (k == "key") q.key = x;
      else if (k == "bend" || k == "wire" || k == "tap") {
        int n = -1; if (!(a >> n) || n < 0 || n >= (int)q.t().pad.size()) continue;
        if (k == "tap") { int h = -1; if (a >> h && h >= 0 && h < 100) q.tap[n] = h; continue; }
        if (k == "wire") { int c = -1; if (a >> c && c >= 0 && c < NWIRE) q.col[n] = c; continue; }
        auto &b = q.bend[n]; b.clear(); ImVec2 e; while (b.size() < 40 && a >> e.x >> e.y) if (std::isfinite(e.x) && std::isfinite(e.y)) b.push_back({std::clamp(e.x, -2000.f, 2000.f), std::clamp(e.y, -2000.f, 2000.f)});
        if (b.empty()) q.bend.erase(n);
      }
      else if (k == "to") { int i = -1, g = 0; a >> i >> g; to.push_back({(int)p.parts.size() - 1, i, g}); } else if (k == "pins") { for (auto &g : q.pin) { std::string t; g = -1; if (!(a >> t)) break; for (auto &f : SPECIAL) if (t == f.second) g = f.first; if (g < 0) { g = atoi(t.c_str()); if (g < -1 || g > 48) g = -1; } } }
      else if (q.v.count(k)) q.v[k] = atoi(x.c_str());
    }
  }
  for (auto &[r, i, g] : to) if (i >= 0 && i < (int)p.parts.size() && g >= 0 && g < (int)p.parts[i].pin.size()) { p.parts[r].on = p.parts[i].uid; p.parts[r].onSig = g; }
  for (auto &q : p.parts) if (q.type == P_RES) { q.v["ohm"] = std::clamp(q.v["ohm"], 1, 10000000); q.v["job"] = std::clamp(q.v["job"], 0, 2); }
  return seen;
}
static void saveProject() { if (g_dir.empty()) return; std::string s = pack(g_p); writeFile(g_dir / "project.ini", Bytes(s.begin(), s.end())); }

static std::vector<std::string> g_undo, g_redo;
static void remember() { auto s = pack(g_p); if (g_undo.empty() || g_undo.back() != s) g_undo.push_back(s); if (g_undo.size() > 100) g_undo.erase(g_undo.begin()); g_redo.clear(); }
// The wiring the emulator was started with, without the buttons, which can change while it runs
static std::string wiringId() { std::ostringstream o; o << g_p.board << ' ' << g_p.v["psram_mb"] << g_p.v["psram_octal"]; for (auto &p : g_p.parts) if (!soft(p.type)) { o << '|' << p.type; for (int g : p.pin) o << ',' << g; for (auto &[k, x] : p.v) if (k != "turn" && k != "color" && k != "active" && k != "addr") o << ';' << x; } return o.str(); }
static std::string g_ranWith;
static void changed() { g_dirty = g_emu.running && wiringId() != g_ranWith; saveProject(); }
static std::string nameOf(const Part &p) { return p.type == P_BUTTON ? p.name + " button" : p.t().single ? p.t().title : p.name; }
static void freshName(Part &p) { static const std::map<int, const char *> k = {{P_LED, "LED"}, {P_POT, "POT"}, {P_JOY, "JOY"}, {P_ENC, "ENC"}, {P_STRIP, "STRIP"}, {P_RES, "R"}}; auto i = k.find(p.type); if (i == k.end()) return; for (int n = 1;; n++) { p.name = i->second + std::to_string(n); bool taken = false; for (auto &q : g_p.parts) taken |= &q != &p && q.name == p.name; if (!taken) return; } }
static void restore(std::vector<std::string> &from, std::vector<std::string> &to, const char *what) {
  if (from.empty()) { say(std::string("Nothing to ") + what + "."); return; }
  to.push_back(pack(g_p)); Project q; unpack(from.back(), q); from.pop_back();
  for (auto &p : g_p.parts) if (p.sent >= 0) g_emu.pin(p.sent, false);
  q.bin = g_p.bin; q.v = g_p.v; g_p = q; changed();
}

// --------------------------------------------------------- pins and rules

struct Note { int level; const char *t; };                     // 3 can't be used, 1 careful, 0 fine but good to know
static Note pinNote(int g) {
  if (g >= 49) return {0, nullptr};
  static const char *boot = "Strapping pin and BOOT button: low at power-on enters flashing mode.", *uart = "UART0, used for flashing and the serial log.", *usb = "USB data line of the native USB port.", *strap = "Strapping pin: a part that pulls it at power-on can change how the board boots.";
  if (g_p.b().mini) switch (g_p.b().chip * 100 + g) {
    case S3 * 100 + 0: return {1, boot}; case C6 * 100 + 15: return {1, "Strapping pin that also drives the blue onboard LED."}; case H2 * 100 + 13: return {1, "Also drives the blue onboard LED."}; case H2 * 100 + 14: return {0, nullptr}; case C5 * 100 + 15: return {0, nullptr};
    case C6 * 100 + 21: case C6 * 100 + 22: case C6 * 100 + 23: case H2 * 100 + 22: case H2 * 100 + 25: return {0, "A hole in the middle of the board, not in the header rows."}; }
  switch (g_p.b().chip) {
  case S3: switch (g) {
    case 0: return {1, boot}; case 3: return {1, "Strapping pin: selects the JTAG source at power-on."}; case 45: return {1, "Strapping pin: sets the flash voltage. A pull-up here can stop the board booting."}; case 46: return {1, "Strapping pin: must not be high while flashing."};
    case 19: case 20: return {1, usb}; case 43: case 44: return {1, uart};
    case 35: case 36: case 37: if (g_p.v["psram_mb"] && g_p.v["psram_octal"]) return {3, "Taken by the octal PSRAM inside the module."}; return {1, "Used inside modules with octal PSRAM (such as N16R8). Not free there."};
    case 38: return {0, "Also drives the onboard RGB LED on DevKitC-1 v1.1."}; case 48: return {0, "Also drives the onboard RGB LED on DevKitC-1 v1.0 and many clones."}; } break;
  case C3: switch (g) {
    case 2: return {1, "Strapping pin: it should be high at power-on. Don't hold a button on it while the board starts."}; case 8: return {1, "Strapping pin that must be high at power-on. It also drives the blue onboard LED, which will flicker with the signal."};
    case 9: return {1, boot}; case 20: case 21: return {1, "UART0. Free if you use USB for Serial."}; } break;
  case ESP32: switch (g) {
    case 0: return {1, boot}; case 2: return {1, "Strapping pin: must be low or free while flashing."}; case 5: return {0, "Strapping pin, harmless for most parts."}; case 12: return {1, "Strapping pin: if it's high at power-on the flash gets the wrong voltage and the board won't boot."}; case 15: return {0, "Strapping pin: low at power-on silences the boot log."};
    case 1: case 3: return {1, uart}; case 6: case 7: case 8: case 9: case 10: case 11: return {3, "Connected to the flash chip inside the module. It can't be used."};
    case 34: case 35: case 36: case 39: return {1, "Input only, with no pull-up inside. A button here needs its own 10k resistor to 3.3 V."}; } break;
  case C6: switch (g) { case 8: return {1, "Strapping pin that also drives the onboard RGB LED."}; case 9: return {1, boot}; case 4: case 5: case 15: return {0, strap}; case 12: case 13: return {1, usb}; case 16: case 17: return {1, uart}; } break;
  case H2: switch (g) { case 8: return {1, "Strapping pin that also drives the onboard RGB LED."}; case 9: return {1, boot}; case 2: case 3: case 25: return {0, strap}; case 13: case 14: return {1, "Used by the 32 kHz crystal: on the DevKitM-1 this header pin isn't connected unless you move a resistor."}; case 26: case 27: return {1, usb}; case 23: case 24: return {1, uart}; } break;
  case C5: switch (g) { case 28: return {1, boot}; case 27: return {1, "Strapping pin that also drives the onboard RGB LED."}; case 2: case 3: case 7: case 25: case 26: return {0, strap}; case 13: case 14: return {1, usb}; case 11: case 12: return {1, uart}; case 15: return {1, "Only connected on modules without PSRAM."}; } break;
  }
  return {0, nullptr};
}
static bool usable(int g) { return onBoard(g) && pinNote(g).level < 3; }
static bool inputOnly(int g) { return g_p.b().chip == ESP32 && g >= 34 && g < 49; }

// Which analog input a pin is: 1 or 2 for the converter, 0 for none
static int adcOf(int g) {
  switch (g_p.b().chip) {
  case S3: return g >= 1 && g <= 10 ? 1 : g >= 11 && g <= 20 ? 2 : 0; case C3: return g <= 4 ? 1 : g == 5 ? 2 : 0; case C6: return g <= 6; case H2: case C5: return g >= 1 && g <= (g_p.b().chip == H2 ? 5 : 6);
  case ESP32: { static const int b[] = {0, 2, 4, 12, 13, 14, 15, 25, 26, 27}; for (int x : b) if (x == g) return 2; return g >= 32 && g <= 39; } }
  return 0;
}
// A free pin for a signal: the usual one if it's free, otherwise an untroublesome one close to a point
static int freePin(int want, ImVec2 near_, bool adc = false) {
  auto ok = [&](int g) { return usable(g) && usersOf(g).empty() && (adc ? adcOf(g) > 0 : !inputOnly(g)); };
  if (want >= 0 && ok(want)) return want;
  int best = -1; float bs = 1e9f;
  for (auto &h : headers()) if (h.gpio < 49 && ok(h.gpio)) { auto n = pinNote(h.gpio); if (adc && inputOnly(h.gpio)) n = {0, nullptr}; float s = (adc && adcOf(h.gpio) == 2 ? 300 : 0) + (!adc && adcOf(h.gpio) == 1 ? 6 : 0) + hypotf(h.p.x - near_.x, h.p.y - near_.y) + (n.t ? 500 + 500 * n.level : 0); if (s < bs) { bs = s; best = h.gpio; } }
  return best;
}
static bool optional(Ref r) { auto k = sigOf(r).prop; return k && (!strcmp(k, "lcd_cs") || !strcmp(k, "lcd_miso") || !strcmp(k, "i2s_sd")) || (g_p.parts[r.part].type == P_BAT && r.sig == 1); }
static void autoWire(int part) {
  Part &p = g_p.parts[part]; auto &chip = g_p.chip();
  for (size_t s = 0; s < p.pin.size(); s++) {
    if (p.pin[s] >= 0) continue;
    Ref r{part, (int)s}; int want = -1;
    if (optional(r) && (!sigOf(r).prop || strcmp(sigOf(r).prop, "lcd_cs"))) continue; // rarely used: left for the user to wire
    if (sigOf(r).bus) for (auto q : refs()) if (q.part == part && canShare(r, q) && pinOf(q) >= 0 && pinOf(q) < 49) { p.pin[s] = pinOf(q); break; }   // touch shares the screen's bus
    if (p.pin[s] >= 0) continue;
    if (sigOf(r).bus) for (auto q : refs()) if (canShare(r, q) && pinOf(q) >= 0 && pinOf(q) < 49 && chip.spis == 1) { p.pin[s] = pinOf(q); break; }   // one SPI port: join the bus
    if (p.pin[s] >= 0) continue;
    std::string k = p.t().sig[s].prop ? p.t().sig[s].prop : "";
    if (k == "lcd_sck" || k == "sd_sck") want = chip.sck; else if (k == "lcd_mosi" || k == "sd_mosi") want = chip.mosi; else if (k == "sd_miso" || k == "tp_do") want = chip.miso; else if (k == "oled_sda") want = chip.sda; else if (k == "oled_scl") want = chip.scl;
    // Next to the part's other wires, or as close to the part as possible
    ImVec2 c = {p.x, p.y}; for (auto &d : p.t().pad) if (d.kind == (int)s) c = at(p, d.x, d.y);
    for (size_t k = 0; k < p.pin.size(); k++) if (p.pin[k] >= 0 && k != s) for (auto &h : headers()) if (h.gpio == p.pin[k]) c = h.p;
    p.pin[s] = freePin(want, c, sigOf(r).adc);
  }
}
static int wireRank(int t) { return isLcd(t) ? 0 : t == P_SD ? 1 : isOled(t) ? 2 : t == P_BUTTON ? 9 : 5; }
static void autoWireAll() { for (int k = 0; k < 10; k++) for (size_t i = 0; i < g_p.parts.size(); i++) if (wireRank(g_p.parts[i].type) == k) autoWire((int)i); }
// Pads of a part and the header pin picked for them
static int padOf(Ref r) { auto &pd = g_p.parts[r.part].t().pad; for (size_t i = 0; i < pd.size(); i++) if (pd[i].kind == r.sig) return (int)i; return -1; }
static bool tapOk(int kind, int g) { return kind == K_GND ? g == GND_ : (kind == K_V33 || kind == K_V5) && (g == V33 || g == V5 || g == BAT_); }
static int tapOf(int part, int pad) {                          // -1: whichever pin is handiest
  if (Ref t = padRef(part, pad); t.ok()) { part = t.part; pad = padOf(t); }
  auto &p = g_p.parts[part]; auto i = p.tap.find(pad); if (i == p.tap.end()) return -1;
  auto h = headers(); if (i->second >= (int)h.size()) return -1; int g = h[i->second].gpio, k = p.t().pad[pad].kind;
  return (k >= 0 ? g == p.pin[k] : tapOk(k, g)) ? i->second : -1;
}
static std::string padTitle(int part, int pad) { auto &p = g_p.parts[part]; std::string n = p.t().pad[pad].name; return nameOf(p) + " " + n.substr(0, n.find(',')); }
static void tapTo(int part, int pad, int hx) {                 // a part's supply or ground wire to one pin of the board, or -1 to leave it to the app
  auto &p = g_p.parts[part]; if (hx < 0 ? !p.tap.count(pad) : tapOf(part, pad) == hx) return;
  remember(); p.bend.erase(pad); if (hx < 0) p.tap.erase(pad); else p.tap[pad] = hx;
  say(padTitle(part, pad) + (hx < 0 ? " goes to the handiest pin again." : " wired to " + pinAt(headers()[hx].gpio) + ".")); changed();
}

// What comes of wiring a signal to a pin that isn't a GPIO
struct Tie { int level; std::string t; };
static Tie tie(Ref r, int g) {
  auto &p = g_p.parts[r.part]; auto &s = sigOf(r); std::string k = s.prop ? s.prop : "", on = g == RST_ ? "the reset pin" : g == GND_ ? "ground" : g == V33 ? "3.3 V" : g == V5 ? "5 V" : "the battery";
  bool hi = g != GND_, hot = g == V5 || g == BAT_;
  if (p.type == P_BUTTON || ((p.type == P_JOY || p.type == P_ENC) && r.sig == 2)) return g == RST_ ? Tie{0, "works as a reset button. The chip stops while it's pressed and starts again when you let go."} : g == GND_ ? Tie{1, "both sides are on ground, so pressing it does nothing."} : Tie{2, "pressing it would short " + on + " to ground."};
  if (isLed(p.type)) return g == RST_ ? Tie{2, "this pin only has a weak pull-up, which can't light an LED and might stop the board from starting."} : p.type == P_IRTX ? Tie{2, "it can't blink here, so it can't send anything. Use a GPIO."} : hi ? Tie{hot ? 1 : 0, "always on while the board has power." + std::string(hot ? " Above 3.3 V it draws more current, so use a bigger resistor." : "")} : Tie{1, "both sides are on ground, so it never lights."};
  if (p.type == P_BUZZER) return g == RST_ ? Tie{2, "this pin only has a weak pull-up, which can't power a buzzer."} : !hi ? Tie{1, "both sides are on ground, so it stays silent."} : p.v.at("active") ? Tie{1, "beeps all the time while the board has power."} : Tie{1, "a passive buzzer needs a changing signal, so it stays silent."};
  if (!s.out) return g == RST_ ? Tie{2, "the part's own signal would keep restarting the board."} : Tie{2, "this is an output of the part, and " + on + " would short it."};
  if (hot && k != "i2s_sd") return {2, "that's more than the 3.3 V this pin is made for."};
  if (k == "lcd_rst") return hi ? Tie{0, std::string(g == RST_ ? "the screen resets together with the board." : "the screen just isn't reset by the code.") + " Use -1 as the reset pin in your code."} : Tie{2, "this keeps the screen in reset, so it stays dark."};
  if (k == "lcd_bl") return hi != (p.v.at("bl_active_low") != 0) ? Tie{0, "the backlight is always on."} : Tie{1, "the backlight is always off."};
  if (k == "lcd_cs" || k == "tp_cs") return hi ? Tie{2, "this part is never selected, so it ignores everything."} : k == "lcd_cs" ? Tie{0, "the screen is always selected. That's fine if nothing else shares its clock and data pins. Use -1 as the CS pin in your code."} : Tie{1, "touch is always selected, so nothing else can answer on its data pin."};
  if (k == "i2s_sd") return hi ? Tie{0, "the amplifier is always on."} : Tie{1, "this switches the amplifier off."};
  return {2, "this signal has to change all the time, so it needs a GPIO."};
}
// The backlight when its pin is wired to a supply instead of a GPIO
static int litBy(int bl) { Part *s = find(P_LCD); int k = s ? sigBy(s->type, "lcd_bl") : -1; if (k < 0 || s->pin[k] < 49) return bl; return (s->pin[k] != GND_) != (s->v["bl_active_low"] != 0) ? bl : 0; }
// Pin numbers for the emulator, which only knows GPIOs. A part that can't work with its wiring loses its clock
static int enginePin(Ref r) {
  int g = pinOf(r); std::string k = sigOf(r).prop; auto &p = g_p.parts[r.part];
  if (g >= 49) return -1;
  bool tp = k == "tp_clk"; if (k == "lcd_sck" || k == "sd_sck" || k == "i2s_bck" || tp)
    for (size_t s = 0; s < p.pin.size(); s++) if (p.pin[s] >= 49) { std::string o = p.t().sig[s].prop ? p.t().sig[s].prop : ""; if ((o.rfind("tp_", 0) == 0) == tp && (tie({r.part, (int)s}, p.pin[s]).level == 2 || (o == "i2s_sd" && p.pin[s] == GND_))) return -1; }
  return g;
}

static void connect(Ref r, int gpio, int hx = -1) {
  int from = pinOf(r), pad = padOf(r); auto &tap = g_p.parts[r.part].tap; if (from == gpio && (gpio < 49 || hx < 0 || tapOf(r.part, pad) == hx)) return;
  remember(); pinOf(r) = gpio; unbend(r); tap.erase(pad); if (railG(gpio) >= 0 && hx >= 0) tap[pad] = hx;
  std::string s = gpio < 0 ? title(r) + " disconnected." : title(r) + (gpio < 49 ? " moved to " : " wired to ") + pinAt(gpio) + ".";
  if (gpio >= 0 && gpio < 49) for (auto o : usersOf(gpio)) if (!(o == r)) {
    if (canShare(r, o)) s = title(r) + " now shares " + pinAt(gpio) + " with " + title(o) + ".";
    else { int to = from < 49 ? from : -1; unbend(o); pinOf(o) = to; s += " " + title(o) + (to < 0 ? " disconnected." : " swapped to " + pinAt(to) + "."); }
  }
  if (gpio >= 49) { auto t = tie(r, gpio).t; t[0] = (char)toupper(t[0]); s += " " + t; }
  say(s + (gpio >= 49 || (g_emu.running && soft(g_p.parts[r.part].type)) ? "" : " Update the pin numbers in your code to match.")); changed();
}

// What the firmware is doing with a pin right now
static std::string pinFunc(int g, const PinState &p) {
  int c = g_p.b().chip;
  if (p.analog) return "Analog input";
  if (pinNote(g).level == 3) return c == ESP32 ? "Flash" : "PSRAM";
  if (c == S3 && (g == 43 || g == 44) && p.fun == 0) return g == 43 ? "UART0 TX" : "UART0 RX";
  if (c == C3 && (g == 21 || g == 20) && p.fun == 0) return g == 21 ? "UART0 TX" : "UART0 RX";
  if (c == ESP32 && (g == 1 || g == 3) && p.fun == 0) return g == 1 ? "UART0 TX" : "UART0 RX";
  if (c == C6 && (g == 16 || g == 17) && p.fun == 0) return g == 16 ? "UART0 TX" : "UART0 RX";
  if (c == H2 && (g == 24 || g == 23) && p.fun == 0) return g == 24 ? "UART0 TX" : "UART0 RX";
  if (c == C5 && (g == 11 || g == 12) && p.fun == 0) return g == 11 ? "UART0 TX" : "UART0 RX";
  if (p.miso2) return "SPI2 MISO";
  if (p.miso3) return "SPI3 MISO";
  switch (p.sig) {
  case 101: return "SPI2 CLK"; case 102: return "SPI2 MISO"; case 103: return "SPI2 MOSI"; case 66: return "SPI3 CLK"; case 67: return "SPI3 MISO"; case 68: return "SPI3 MOSI"; case 71: return "SPI3 CS";
  case 300: case 302: return p.sig == 300 ? "I2C0 SCL" : "I2C1 SCL"; case 301: case 303: return p.sig == 301 ? "I2C0 SDA" : "I2C1 SDA";
  }
  if (c == S3) switch (p.sig) { case 172: case 173: return "SDMMC CLK"; case 178: case 179: return "SDMMC CMD"; case 180: case 213: return "SDMMC D0"; }
  if (p.sig >= 110 && p.sig <= 115) return "SPI2 CS";
  if (p.sig >= 500 && p.sig < 516) return "PWM ch" + std::to_string(p.sig - 500);
  if (p.sig != 256 && p.sig != 0xffff && p.outEn) return "signal " + std::to_string(p.sig >= 1000 ? p.sig - 1000 : p.sig);
  if (p.sig == 256 && p.outEn) return "OUT";
  if (c != S3 && p.sig == 0xffff) return "";                    // JTAG or flash by default, not the firmware's choice
  if (p.input && p.pullup) return p.irq ? "IN irq" : "IN pull-up";
  if (p.input && (p.pulldown || p.irq)) return p.irq ? "IN irq" : "IN pull-dn";
  return "";
}
static bool isSignal(const PinState &p) { return p.miso2 || p.miso3 || (p.sig != 256 && p.sig != 0xffff); }

struct Check { int level; std::string text; };                 // 2 won't work, 1 careful, 0 good to know
static std::vector<Check> checks() {
  std::vector<Check> r; auto all = refs(); int c = g_p.b().chip;
  for (size_t i = 0; i < all.size(); i++) {
    Ref n = all[i]; int g = pinOf(n); Part &p = g_p.parts[n.part]; std::string who = title(n) + " on " + pinAt(g) + ": ";
    if (g < 0) { if (!optional(n)) r.push_back({1, title(n) + " isn't connected."}); continue; }
    if (g >= 49 && onBoard(g)) { auto t = tie(n, g); r.push_back({t.level, who + t.t}); continue; }
    for (size_t j = 0; j < i; j++) if (pinOf(all[j]) == g && !canShare(n, all[j])) r.push_back({2, who + "also used by " + title(all[j]) + "."});
    if (!onBoard(g)) { r.push_back({2, who + "this pin isn't on the board's headers."}); continue; }
    auto q = pinNote(g); if (inputOnly(g) && pulled(n) == 1) q = {0, nullptr};
    if (q.level == 3) { std::string t = q.t; t[0] = (char)tolower(t[0]); r.push_back({2, who + t}); continue; }
    if (sigOf(n).adc && !adcOf(g)) { r.push_back({2, who + "this pin can't measure a voltage. Use one of the analog inputs."}); continue; }
    if (sigOf(n).adc && adcOf(g) == 2 && (c == ESP32 || c == C3)) r.push_back({1, who + (c == C3 ? "ADC2 isn't reliable on the C3. GPIO 0 to 4 are better." : "ADC2 pins can't be read while Wi-Fi is on. GPIO 32 to 39 always work.")});
    if (sigOf(n).adc && inputOnly(g)) continue;
    if (inputOnly(g) && sigOf(n).out) { r.push_back({2, who + "GPIO 34 to 39 can only be inputs, so the ESP32 can't drive this part from here."}); continue; }
    if (c == C3 && isOled(p.type) && (g == 8 || g == 9)) {
      r.push_back({0, who + (g == 8 ? "fine for an OLED, whose pull-ups keep this strapping pin high at power-on. The blue onboard LED will flicker with the signal."
                                    : "fine for an OLED, whose pull-ups keep this strapping pin high at power-on. It's also the BOOT button, so pressing that disturbs the screen.")});
      continue;
    }
    if (q.t) { std::string t = q.t; if (islower((unsigned char)t[1])) t[0] = (char)tolower(t[0]); r.push_back({q.level, who + t}); }
    if (c == S3 && isLcd(p.type) && n.sig == sigBy(p.type, "lcd_bl") && g == 13)
      r.push_back({1, who + "this is the default SPI MISO. With Arduino core 2, starting the screen's SPI takes this pin and the backlight goes out. Use another pin, or attach the backlight after the screen starts."});
  }
  for (size_t i = 0; i < g_p.parts.size(); i++) {
    auto &p = g_p.parts[i]; Ref n{(int)i, 0};
    if (isLed(p.type)) {
      std::string who = title(n); int k = inLine(n);
      if (k < 0) r.push_back({1, who + " has no resistor, which can burn out the LED or the pin. Add part > Resistor puts one in; 220 ohm suits most LEDs."});
      else if (float ma = ledMa(p, g_p.parts[k].v["ohm"]); ma > 20) r.push_back({1, g_p.parts[k].name + ": with this value " + who + " draws about " + std::to_string((int)(ma + .5f)) + " mA, more than a pin should give. Use 100 ohm or more."});
    }
    for (auto &[pad, h] : p.tap) if (int k = p.t().pad[pad].kind, x = tapOf((int)i, pad); k < 0 && x >= 0) {   // supply wires moved by hand
      int g = headers()[x].gpio; std::string who = padTitle((int)i, pad) + " on " + pinAt(g) + ": ";
      if (p.type == P_BAT && k == K_V5) { if (g == V33) r.push_back({2, who + "the battery board gives 5 V here, which would damage the ESP32."}); else if (g == BAT_) r.push_back({1, who + "this output gives 5 V, but the pin expects a bare battery."}); }
      else if (k == K_V33 && g != V33) r.push_back(p.type == P_POT || p.type == P_ENC || p.type == P_JOY ? Check{2, who + "its outputs would go above the 3.3 V that the ESP32's pins can take."} : Check{1, who + "only for modules with their own regulator, and their data pins must stay at 3.3 V."});
      else if (k == K_V5 && g == V33) r.push_back({1, who + (p.type == P_STRIP ? "the LEDs are dimmer and blue may look weak. Many LEDs draw more than this pin can give." : "it works, but quieter.")});
    }
    if (p.type == P_RES) { Ref t = targetOf(p); if (t.ok() && p.v["job"] == 2 && pinOf(t) == RST_) r.push_back({2, p.name + " pulls the reset pin to ground, so the chip may never start."}); if (!t.ok()) r.push_back({1, p.name + " isn't connected. Drag one of its legs to a part's pin."}); else if (p.v["job"] == 2 && g_p.parts[t.part].type == P_BUTTON) r.push_back({1, p.name + " pulls " + title(t) + " to ground, and so does pressing it, so the pin never goes high. Drag that leg to a 3.3 V pin instead."}); }
  }
  Part *a = find(P_LCD), *b = find(P_SD);
  if (a && b && g_p.chip().spis == 1 && a->pin[0] >= 0 && b->pin[0] >= 0 && a->pin[0] < 49 && b->pin[0] < 49 && (a->pin[0] != b->pin[0] || a->pin[1] != b->pin[1]))
    r.push_back({2, std::string("The ") + g_p.chip().name + " has one free SPI port, so the screen and the microSD card need the same clock and data pins. Drag the card's SCK and MOSI onto the screen's pins to share them."});
  // Wired, but the running firmware never touched the pin: usually a pin number that differs in the code
  PinState ps[49]; bool settled;
  { std::lock_guard<std::mutex> l(g_emu.m); std::copy(g_emu.pins, g_emu.pins + 49, ps); settled = g_emu.running && g_emu.nowUs > 4000000; }
  if (settled) for (auto n : all) { int g = pinOf(n); if (g < 49 && usable(g) && pinFunc(g, ps[g]).empty() && !(pulled(n) && ps[g].input)) r.push_back({1, title(n) + " on " + pinAt(g) + ": the running firmware isn't using this pin. Check the pin number in your code."}); }
  std::stable_sort(r.begin(), r.end(), [](auto &a, auto &b) { return a.level > b.level; });
  return r;
}
static std::string pinsHeader() {
  std::string s = "#pragma once\n// Pin map from Esp32 Sandbox: " + g_p.name + ", " + g_p.b().title + "\n";
  for (auto r : refs()) if (pinOf(r) >= 49) s += "#define " + macroOf(g_p.parts[r.part], r.sig) + " -1   // wired to " + pinAt(pinOf(r)) + "\n"; else { char l[120]; snprintf(l, sizeof l, "#define %-12s %d\n", macroOf(g_p.parts[r.part], r.sig).c_str(), pinOf(r)); s += l; }
  return s;
}

// ------------------------------------------------- starting points, tidying

static int addPart(Project &p, int type, float x, float y, int rot, std::vector<int> pins, const char *name = "", const char *key = "") {
  Part q = makePart(type); q.x = snap(x); q.y = snap(y); q.rot = rot; q.name = name; q.key = key; for (size_t i = 0; i < pins.size() && i < q.pin.size(); i++) q.pin[i] = pins[i];
  p.parts.push_back(q); return (int)p.parts.size() - 1;
}

static float (*g_rate)() = nullptr;                            // tells how untidy the real wires are
// Put every part on the side of the board where its pins are, in the order that crosses the fewest wires
static float tidyAt(int rot) {
  struct Item { std::vector<int> m; float w, h, want = 0, dy = 0; int side = 0; int fixed = 0; bool pair = false; std::vector<ImVec2> off; };
  auto &P = g_p.parts; std::vector<Item> it; std::vector<bool> used(P.size());
  g_p.rot = rot;
  std::map<int, HPin> hp; for (auto &h : headers()) if (h.gpio < 49) hp[h.gpio] = h;
  auto btn = [&](const char *n) { for (size_t i = 0; i < P.size(); i++) if (P[i].type == P_BUTTON && !used[i] && P[i].name == n) return (int)i; return -1; };
  // Four direction or face buttons stay together as a cross
  for (auto &names : {std::array<const char *, 4>{"UP", "DOWN", "LEFT", "RIGHT"}, std::array<const char *, 4>{"X", "B", "Y", "A"}}) {
    Item c; for (auto n : names) { int k = btn(n); if (k >= 0) c.m.push_back(k); }
    if (c.m.size() < 4) continue;
    c.off = {{12.7f, 4}, {12.7f, 21.78f}, {4, 12.89f}, {21.4f, 12.89f}}; c.w = 25.4f; c.h = 25.78f; for (int k : c.m) used[k] = true; it.push_back(c);
  }
  // Other buttons go in rows of up to three
  { Item c; for (size_t i = 0; i < P.size(); i++) if (P[i].type == P_BUTTON && !used[i]) { c.m.push_back((int)i); used[i] = true; if (c.m.size() == 3) { it.push_back(c); c = Item(); } } if (!c.m.empty()) it.push_back(c); }
  auto rowOrder = [&](Item &c) { int l = -1, r = -1; for (size_t k = 0; k < c.m.size(); k++) if (P[c.m[k]].name == "LEFT") l = (int)k; else if (P[c.m[k]].name == "RIGHT") r = (int)k; return l >= 0 && r >= 0; };   // left stays left of right
  for (auto &c : it) if (c.off.empty() && rowOrder(c)) std::stable_sort(c.m.begin(), c.m.end(), [&](int a, int b) { auto w = [&](int k) { return P[k].name == "LEFT" ? 0 : P[k].name == "RIGHT" ? 2 : 1; }; return w(a) < w(b); });
  for (auto &c : it) if (c.off.empty()) { for (size_t k = 0; k < c.m.size(); k++) c.off.push_back({4 + 11.43f * k, 4}); c.w = 8 + 11.43f * (c.m.size() - 1); c.h = 8; }
  // An LED and its resistor stay in one line
  for (size_t i = 0; i < P.size(); i++) if (isLed(P[i].type)) if (int k = inLine({(int)i, 0}); k >= 0) { Item c; c.m = {(int)i, k}; c.pair = true; c.w = 25.4f; c.h = 12; used[i] = used[k] = true; it.push_back(c); }
  auto gpios = [&](int k) { if (P[k].type != P_RES) return P[k].pin; std::vector<int> v; if (Ref t = targetOf(P[k]); t.ok()) v.push_back(pinOf(t)); return v; };
  for (size_t i = 0; i < P.size(); i++) if (!used[i]) { Item c; c.m = {(int)i}; Box z = own(P[i]); bool side = P[i].type == P_POT || P[i].type == P_IRRX; c.w = side ? z.y1 - z.y0 : z.x1 - z.x0; c.h = side ? z.x1 - z.x0 : z.y1 - z.y0; if (isLcd(P[i].type)) c.fixed = 1; if (P[i].type == P_BAT || P[i].type == P_AMP) c.fixed = 2; it.push_back(c); }
  for (auto &c : it) { float s = 0, y = 0; int n = 0; for (int k : c.m) for (int g : gpios(k)) if (hp.count(g)) { s += (hp[g].side != 0) == (rot == 0) ? 1 : -1; y += hp[g].p.y; n++; } c.side = c.fixed ? c.fixed - 1 : s > 0; c.want = n ? y / n : (bodyB().y0 + bodyB().y1) / 2; }
  Box bb = bodyB();
  const float midX = (bb.x0 + bb.x1) / 2;
  auto place = [&] {
    for (int sd = 0; sd < 2; sd++) {
      std::vector<Item *> l; int wires = 0; for (auto &c : it) if (c.side == sd) { l.push_back(&c); for (int k : c.m) wires += (int)P[k].pin.size() + 1; }
      // Wires from the other side that end on this one need room as well
      for (auto &c : it) if (c.side != sd) for (int k : c.m) for (int g : P[k].pin) if (hp.count(g) && (hp[g].p.x > midX) == (sd == 1)) wires++;
      if (l.empty()) continue;
      const float lane = 8 + .95f * wires, gap = 7.62f, room = std::max(bb.y1 - bb.y0 + 12, 66.f);
      // Parts with many pins facing the board stand right beside it, so that nobody's wires have to find a way between other parts
      auto heavy = [&](Item *c) { if (c->m.size() != 1) return false; Part &p = P[c->m[0]]; int n = 0; for (auto &d : p.t().pad) n += d.dir < 2 && d.kind >= 0 && p.pin[d.kind] >= 0; return n >= 4; };
      std::stable_partition(l.begin(), l.end(), heavy);
      std::vector<std::vector<Item *>> col(1); float h = 0;
      for (auto *c : l) { if (h > 0 && h + c->h > room) { col.push_back({}); h = 0; } col.back().push_back(c); h += c->h + gap; }
      for (auto &q : col) std::sort(q.begin(), q.end());         // top to bottom as in the list
      float x = sd ? bb.x1 + lane : bb.x0 - lane;
      for (auto &q : col) {
        float th = -gap, mid = 0, mw = 0; for (auto *c : q) { th += c->h + gap; mid += c->want; mw = std::max(mw, c->w); }
        float y = std::clamp(mid / q.size() - th / 2, bb.y0 - 4, std::max(bb.y0 - 4, bb.y1 + 4 - th));
        for (auto *c : q) {
          float cx = sd ? x : x - c->w;
          for (size_t k = 0; k < c->m.size(); k++) {
            Part &p = P[c->m[k]]; auto &t = p.t();
            p.rot = isLcd(p.type) || (isOled(p.type) && p.type != P_OLED91) ? 0 : p.type == P_BUTTON ? (sd ? 2 : 0) : p.type == P_POT || p.type == P_IRRX ? (sd ? 1 : 3) : p.type == P_ENC ? (sd ? 2 : 0) : (sd ? 0 : 2);
            if (c->pair) { float d = k ? 0 : 15.24f; p.x = sd ? cx + d : cx + c->w - d; p.y = y + (sd ? 10.8f : 1.2f); }
            else if (p.type == P_BUTTON) { p.x = cx + c->off[k].x; p.y = y + c->off[k].y; }
            else { p.x = p.y = 0; Box z = body(p); p.x = cx - z.x0; p.y = y - z.y0; }
            p.x = snap(p.x); p.y = snap(p.y); p.y += level(p) + c->dy; (void)t;
          }
          y += c->h + gap;
        }
        x += (sd ? 1 : -1) * (mw + 12);
      }
    }
  };
  auto cost = [&] {
    struct S { ImVec2 a, b; }; std::vector<S> w; float len = 0;
    for (auto &p : P) for (auto &d : p.t().pad) if (d.kind >= 0 && hp.count(p.pin[d.kind])) { S s{at(p, d.x, d.y), hp[p.pin[d.kind]].p}; w.push_back(s); len += fabsf(s.a.x - s.b.x) + fabsf(s.a.y - s.b.y); if ((s.a.x < midX) != (s.b.x < midX)) len += 60; }
    int x = 0; auto cr = [](ImVec2 a, ImVec2 b, ImVec2 c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
    for (size_t i = 0; i < w.size(); i++) for (size_t j = 0; j < i; j++) if (cr(w[i].a, w[i].b, w[j].a) * cr(w[i].a, w[i].b, w[j].b) < 0 && cr(w[j].a, w[j].b, w[i].a) * cr(w[j].a, w[j].b, w[i].b) < 0) x++;
    return x * 25.f + len;
  };
  std::stable_sort(it.begin(), it.end(), [](auto &a, auto &b) { return a.want < b.want; });
  place(); float best = cost();
  for (bool more = true; more;) {
    more = false;
    for (size_t i = 0; i < it.size(); i++) {
      if (!it[i].fixed) { it[i].side ^= 1; place(); float c = cost(); if (c < best - .1f) { best = c; more = true; } else it[i].side ^= 1; }
      for (size_t j = i + 1; j < it.size(); j++) { std::swap(it[i], it[j]); place(); float c = cost(); if (c < best - .1f) { best = c; more = true; } else std::swap(it[i], it[j]); }
      // The buttons inside a row can trade places too
      if (it[i].m.size() < 4 && !it[i].pair && !rowOrder(it[i])) for (size_t a = 0; a < it[i].m.size(); a++) for (size_t b = a + 1; b < it[i].m.size(); b++) { std::swap(it[i].m[a], it[i].m[b]); place(); float c = cost(); if (c < best - .1f) { best = c; more = true; } else std::swap(it[i].m[a], it[i].m[b]); }
    }
  }
  place(); if (!g_rate) return best;
  // Now with real wires: try other sides, orders and heights, and keep what gives the cleanest result
  auto t0 = std::chrono::steady_clock::now(); auto late = [&] { return std::chrono::duration<float>(std::chrono::steady_clock::now() - t0).count() > 2.4f; };
  best = g_rate(); float top = best; auto keep = it; unsigned dice = 7; auto roll = [&](size_t n) { dice = dice * 1103515245u + 12345u; return (size_t)(dice >> 16) % n; };
  auto better = [&] { place(); float c = g_rate(); if (c >= best - .5f) return false; best = c; return true; };
  auto rows = [&] { for (auto &c : it) for (float d : {2.54f, -2.54f}) if (!late() && fabsf(c.dy + d) < 2.6f) { c.dy += d; if (better()) break; c.dy -= d; } };   // each part alone, one row of pins up or down
  for (int round = 0; round < 12 && !late() && !it.empty(); round++) {
  if (round) {                                                 // from another starting point
    it = keep; for (int k = 0; k < 2; k++) { size_t a = roll(it.size()), b = roll(it.size()); if (a != b) std::swap(it[a], it[b]); if (auto &c = it[roll(it.size())]; !c.fixed && roll(2)) c.side ^= 1; it[a].want += roll(2) ? 10 : -10; it[b].dy = 0; }
    place(); best = g_rate();
  }
  for (bool more = true; more && !late();) {
    more = false; rows();
    for (size_t i = 0; i < it.size() && !late(); i++) {
      if (!it[i].fixed) { it[i].side ^= 1; if (better()) more = true; else it[i].side ^= 1; }
      for (size_t j = i + 1; j < it.size() && !late(); j++) if (it[i].side == it[j].side) { std::swap(it[i], it[j]); if (better()) more = true; else std::swap(it[i], it[j]); }
      for (float d : {7.62f, -7.62f}) { it[i].want += d; if (better()) more = true; else it[i].want -= d; }
      if (it[i].m.size() < 4 && !it[i].pair && !rowOrder(it[i])) for (size_t a = 0; a < it[i].m.size(); a++) for (size_t b = a + 1; b < it[i].m.size() && !late(); b++) { std::swap(it[i].m[a], it[i].m[b]); if (better()) more = true; else std::swap(it[i].m[a], it[i].m[b]); }
    }
  }
  if (best < top) { top = best; keep = it; }
  }
  it = keep; best = top; place(); return best;
}
static void tidy() {
  auto rate = g_rate; g_rate = nullptr; float a = tidyAt(0); int rot = 0;   // which way up first, by a quick look; then the real wires
  if (find(P_LCD) && tidyAt(2) < a * .7f - 60) rot = 2;        // everything else can go on either side
  g_rate = rate; tidyAt(rot);
}

// Projects from before resistors were parts: give each LED the one it had built in
static void migrate(Project &q) {
  if (q.uneven || q.old) { q.uneven = false; levelAll(q); }
  if (q.small && !q.old) {
    q.small = false; std::swap(g_p, q); auto &P = g_p.parts; bool crowded = false;
    for (size_t i = 0; i < P.size(); i++) if (P[i].type > P_OLED13) { crowded |= body(P[i]).hits(bodyB(), 1); for (size_t k = 0; k < P.size(); k++) crowded |= k != i && body(P[i]).hits(body(P[k]), .3f); }
    if (crowded) tidy();
    std::swap(g_p, q);
  }
  if (!q.old) return;
  q.old = false; std::swap(g_p, q); bool crowded = false; auto &P = g_p.parts; size_t n = P.size();
  for (size_t i = 0; i < n; i++) if (isLed(P[i].type)) {
    Part r = makePart(P_RES); r.x = P[i].x; r.y = P[i].y; r.rot = P[i].rot; r.on = P[i].uid; ImVec2 d = turn({15.24f, 0}, r.rot); P[i].x += d.x; P[i].y += d.y; P.push_back(r); freshName(P.back());
  }
  if (P.size() > n) for (size_t i = 0; i < P.size(); i++) if (isLed(P[i].type) || i >= n) { crowded |= body(P[i]).hits(bodyB(), 2); for (size_t k = 0; k < P.size(); k++) crowded |= k != i && body(P[i]).hits(body(P[k]), .5f); }
  if (crowded) tidy();
  std::swap(g_p, q);
}

// kind 0: just the board; 1: the parts and pins that the demo for that chip uses
static Project starter(int board, int kind) {
  Project p; p.board = board; p.x = snap(73.66f); p.y = 10.16f; p.name = BOARD[board].title; int c = BOARD[board].chip;
  ramOf(p);
  if (!kind) return p;
  if (kind == 2) {                                             // everything at once, for parts_demo
    addPart(p, P_LCD28T, 0, 0, 0, {12, 11, 10, 9, 14, 21, -1, 12, 47, 11, 13, 48}); addPart(p, P_POT, 0, 0, 0, {1}, "POT1"); addPart(p, P_JOY, 0, 0, 0, {4, 5, 6}, "JOY1"); addPart(p, P_ENC, 0, 0, 0, {15, 16, 17}, "ENC1"); addPart(p, P_IRRX, 0, 0, 0, {7}); { int k = addPart(p, P_IRTX, 0, 0, 0, {8}), r = addPart(p, P_RES, 0, 0, 0, {}, "R2"); p.parts[r].on = p.parts[k].uid; }
    int k = addPart(p, P_STRIP, 0, 0, 0, {18}, "STRIP1"); p.parts[k].v["count"] = 16; p.parts[k].v["shape"] = 1; { int k = addPart(p, P_LED, 0, 0, 0, {42}, "LED1"), r = addPart(p, P_RES, 0, 0, 0, {}, "R1"); p.parts[r].on = p.parts[k].uid; } addPart(p, P_BAT, 0, 0, 0, {2, -1}); addPart(p, P_AMP, 0, 0, 0, {39, 40, 41, -1});
    p.name = "Parts demo"; std::swap(g_p, p); tidy(); std::swap(g_p, p); return p;
  }
  if (BOARD[board].mini) {                                     // same parts as the C3 mini: OLED, three buttons, buzzer
    static const std::map<int, std::array<int, 6>> q = {{S3, {8, 9, 11, 6, 5, 4}}, {C6, {20, 19, 3, 2, 1, 0}}, {H2, {12, 11, 5, 4, 1, 0}}, {C5, {9, 10, 8, 0, 1, 4}}, {ESP32, {21, 22, 4, 25, 26, 27}}};   // SDA, SCL, buzzer, left, OK, right
    auto &a = q.at(c); p.x = 33.02f; p.y = 7.62f;
    addPart(p, P_OLED, 10.16f, 8.89f, 0, {a[0], a[1]}); addPart(p, P_BUZZER, 60.96f, 30.48f, 0, {a[2]});
    addPart(p, P_BUTTON, 72.4f, 30.48f, 3, {a[3]}, "LEFT", "Left"); addPart(p, P_BUTTON, 80.01f, 30.48f, 3, {a[4]}, "OK", "Return"); addPart(p, P_BUTTON, 87.63f, 30.48f, 3, {a[5]}, "RIGHT", "Right");
    Project keep = std::move(g_p); g_p = p; tidy(); p = g_p; g_p = std::move(keep); return p;
  }
  if (c == S3) {
    static const struct { const char *n, *k; int pin; float x, y; int r; } b[] = {{"UP", "Up", 4, 214, 98, 0}, {"DOWN", "Down", 5, 214, 280, 0}, {"LEFT", "Left", 6, 109, 189, 0}, {"RIGHT", "Right", 7, 319, 189, 0}, {"A", "X", 15, 634, 189, 0}, {"B", "Z", 16, 529, 280, 0}, {"X", "S", 17, 529, 98, 0}, {"Y", "A", 18, 424, 189, 0}, {"SELECT", "Backspace", 1, 1236, 105, 2}, {"START", "Return", 2, 1362, 105, 2}};
    for (auto &q : b) addPart(p, P_BUTTON, q.x / 11.0236f, q.y / 11.0236f, q.r, {q.pin}, q.n, q.k);
    addPart(p, P_LCD, 51.57f, 41.91f, 0, {12, 11, 10, 9, 14, 13}); addPart(p, P_SD, 113.6f, 29.21f, 0, {39, 38, 40, 41}); addPart(p, P_BUZZER, 118.8f, 53.34f, 0, {21});
    p.name = "S3 handheld"; std::swap(g_p, p); tidy(); std::swap(g_p, p); return p;
  }
  if (c == C3) {
    p.x = 33.02f; p.y = 7.62f;
    addPart(p, P_OLED, 10.16f, 8.89f, 0, {8, 9}); addPart(p, P_BUZZER, 60.96f, 30.48f, 0, {0});
    addPart(p, P_BUTTON, 72.4f, 30.48f, 3, {1}, "LEFT", "Left"); addPart(p, P_BUTTON, 80.01f, 30.48f, 3, {2}, "OK", "Return"); addPart(p, P_BUTTON, 87.63f, 30.48f, 3, {3}, "RIGHT", "Right");
    p.name = "C3 mini OLED"; return p;
  }
  static const std::map<int, std::array<std::vector<int>, 5>> pins = {   // screen, OLED, card, buzzer, buttons: the demo sketch's pins.h
    {ESP32, {{{14, 13, 27, 26, 25, 33}, {21, 22}, {18, 23, 19, 5}, {32}, {17, 16, 4}}}},
    {C6, {{{6, 7, 10, 11, 2, 3}, {22, 23}, {6, 7, 0, 1}, {21}, {20, 19, 18}}}},
    {H2, {{{4, 5, 1, 3, 2, 0}, {12, 25}, {4, 5, 10, 11}, {22}, {8, 9}}}},
    {C5, {{{6, 7, 10, 8, 9, 3}, {23, 24}, {6, 7, 2, 0}, {1}, {4, 5, 28}}}}};
  auto &q = pins.at(c); static const char *n[] = {"LEFT", "OK", "RIGHT"}, *k[] = {"Left", "Return", "Right"};
  addPart(p, P_LCD, 0, 0, 0, q[0]); addPart(p, P_OLED, 0, 0, 0, q[1]); addPart(p, P_SD, 0, 0, 0, q[2]); addPart(p, P_BUZZER, 0, 0, 0, q[3]);
  for (size_t i = 0; i < q[4].size(); i++) addPart(p, P_BUTTON, 0, 0, 0, {q[4][i]}, n[i], k[i]);
  p.name = std::string(CHIP[c].name) + " demo";
  std::swap(g_p, p); tidy(); std::swap(g_p, p); return p;
}
