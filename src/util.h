#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <mutex>
#include <atomic>
#include <thread>
#include <filesystem>
#include <chrono>
namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

fs::path P(const std::string &utf8);
std::string U(const fs::path &p);
bool readFile(const fs::path &p, Bytes &out);
bool writeFile(const fs::path &p, const Bytes &d);

// Turns whatever .bin the user picked into a complete flash image.
struct FlashResult { bool ok = false; std::string error, note; };
int imageChip(const fs::path &bin, std::string *other = nullptr);   // which chip a .bin was built for (see model.h), or -1
FlashResult buildFlash(int chip, const char *suffix, const fs::path &bin, const fs::path &assets, const fs::path &flash, const fs::path &sig);

// SD card image <-> folder on the PC.
bool sdBuild(const fs::path &folder, const fs::path &img, std::string &err);
// live: the firmware is still running, so only look at files that seem to have changed
int sdSyncBack(const fs::path &img, const fs::path &folder, std::string &err, bool live = false);
uint64_t folderStamp(const fs::path &folder);

// Live state of one GPIO, as the emulator reports it.
struct PinState {
  bool level = true, driven = false, pullup = false, pulldown = false, input = false, irq = false, miso2 = false, miso3 = false, outEn = false, analog = false;
  int sig = 256, toggles = 0, fun = 0;
};
struct Edge { int64_t t; bool level; };

struct Launch { std::string machine; std::vector<std::pair<std::string, std::string>> props; int psramMb = 0; bool octal = false, sd = false, wifi = false, internet = true; };
struct Frame { std::vector<uint16_t> px; int w = 0, h = 0; uint64_t no = 0; };

// Emulator process and its links.
struct Emu {
  std::mutex m;
  Frame frame[2]; uint8_t bright[2] = {0, 0};                  // 0: the SPI screen, 1: the OLED
  uint8_t buzLevel = 0, sdWrites = 0; uint32_t buzFreq = 0;
  std::string uart, usb, notes;
  PinState pins[49]; uint32_t spiRate[2] = {0, 0}; uint32_t pwmFreq[16] = {0}; int pwmDuty[16] = {0}; uint32_t rgb[49] = {}; Bytes strip[49];   // onboard RGB LED by pin, 0xRRGGBB
 
  std::vector<Edge> edges[49]; int64_t nowUs = 0; std::chrono::steady_clock::time_point nowAt;
  std::atomic<bool> running{false};
  std::atomic<bool> quit{false};
  bool start(const Launch &c, const fs::path &exe, const fs::path &work, std::string &err);
  void stop();
  bool alive();
  bool died() { return proc && !alive(); }                    // ended without being asked to
  void pin(int gpio, bool pressed);
  void touch(bool down, float x, float y);                    // 0 to 1 across the panel, held upright
  bool tell(const void *d, int n);
  void drive(int gpio, int level);                            // 0, 1, or 2 to let go
  void analog(int gpio, int mv);                              // -1 to let go
  int runId = 0;
  int webPort = 0, apPort = 0; std::string wifi, ap;          // where the firmware's web server shows up on this computer; the network it joined, and its own
  std::string irSent; uint32_t irCount = 0;                   // what the IR transmitter sent last
  std::mutex pm; std::vector<int16_t> pcm; int pcmRate = 0; std::atomic<uint32_t> pcmCount{0}, pcmLoud{0};   // sound for the I2S amplifier, mixed to one channel
  void sendSerial(const std::string &s, bool usbPort);
  ~Emu() { stop(); }
private:
  intptr_t proc = 0, job = 0;
  intptr_t lst[3] = {-1, -1, -1}, con[3] = {-1, -1, -1};
  std::thread th[3];
  void reader(int i);
  void board(Bytes &b);
};
