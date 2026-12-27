#pragma once
#if CONFIG_IDF_TARGET_ESP32
#define CHIP "ESP32"
#define LCD_SCK 14
#define LCD_MOSI 13
#define LCD_CS 27
#define LCD_DC 26
#define LCD_RST 25
#define LCD_BL 33
#define SD_SCK 18
#define SD_MOSI 23
#define SD_MISO 19
#define SD_CS 5
#define OLED_SDA 21
#define OLED_SCL 22
#define BUZZER 32
#define BUTTONS {17, 16, 4}
#elif CONFIG_IDF_TARGET_ESP32C6
#define CHIP "ESP32-C6"
#define LCD_SCK 6
#define LCD_MOSI 7
#define LCD_CS 10
#define LCD_DC 11
#define LCD_RST 2
#define LCD_BL 3
#define SD_SCK 6
#define SD_MOSI 7
#define SD_MISO 0
#define SD_CS 1
#define OLED_SDA 22
#define OLED_SCL 23
#define BUZZER 21
#define BUTTONS {20, 19, 18}
#elif CONFIG_IDF_TARGET_ESP32H2
#define CHIP "ESP32-H2"
#define LCD_SCK 4
#define LCD_MOSI 5
#define LCD_CS 1
#define LCD_DC 3
#define LCD_RST 2
#define LCD_BL 0
#define SD_SCK 4
#define SD_MOSI 5
#define SD_MISO 10
#define SD_CS 11
#define OLED_SDA 12
#define OLED_SCL 25
#define BUZZER 22
#define BUTTONS {8, 9}
#elif CONFIG_IDF_TARGET_ESP32C5
#define CHIP "ESP32-C5"
#define LCD_SCK 6
#define LCD_MOSI 7
#define LCD_CS 10
#define LCD_DC 8
#define LCD_RST 9
#define LCD_BL 3
#define SD_SCK 6
#define SD_MOSI 7
#define SD_MISO 2
#define SD_CS 0
#define OLED_SDA 23
#define OLED_SCL 24
#define BUZZER 1
#define BUTTONS {4, 5, 28}
#elif CONFIG_IDF_TARGET_ESP32S3
#define CHIP "ESP32-S3"
#define LCD_SCK 12
#define LCD_MOSI 11
#define LCD_CS 10
#define LCD_DC 9
#define LCD_RST 14
#define LCD_BL 13
#define SD_SCK 39
#define SD_MOSI 38
#define SD_MISO 40
#define SD_CS 41
#define OLED_SDA 8
#define OLED_SCL 18
#define BUZZER 21
#define BUTTONS {4, 5, 6}
#elif CONFIG_IDF_TARGET_ESP32C3
#define CHIP "ESP32-C3"
#define LCD_SCK 4
#define LCD_MOSI 6
#define LCD_CS 7
#define LCD_DC 5
#define LCD_RST 10
#define LCD_BL 21
#define SD_SCK 4
#define SD_MOSI 6
#define SD_MISO 20
#define SD_CS 2
#define OLED_SDA 8
#define OLED_SCL 9
#define BUZZER 0
#define BUTTONS {1, 3}
#endif
