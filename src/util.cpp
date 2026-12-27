#include "util.h"
#include <fstream>
#include <sstream>
#include <cstring>

fs::path P(const std::string &s) { return fs::path(std::u8string((const char8_t *)s.data(), s.size())); }
std::string U(const fs::path &p) { auto s = p.u8string(); return std::string((const char *)s.data(), s.size()); }

bool readFile(const fs::path &p, Bytes &out) {
  std::ifstream f(p, std::ios::binary);
  if (!f) return false;
  f.seekg(0, std::ios::end);
  auto n = f.tellg();
  if (n < 0) return false;
  f.seekg(0);
  out.resize((size_t)n);
  f.read((char *)out.data(), n);
  return f.good() || n == 0;
}
bool writeFile(const fs::path &p, const Bytes &d) {
  std::ofstream f(p, std::ios::binary | std::ios::trunc);
  f.write((const char *)d.data(), d.size());
  return f.good();
}

// ---------------------------------------------------------------- firmware

static uint32_t rd32(const Bytes &b, size_t o) { uint32_t x; memcpy(&x, &b[o], 4); return x; }
static bool isTable(const Bytes &b, size_t o) { return b.size() >= o + 32 && b[o] == 0xAA && b[o + 1] == 0x50; }
static bool isApp(const Bytes &b, size_t o) { return b.size() > o + 0x40 && b[o] == 0xE9 && rd32(b, o + 0x20) == 0xABCD5432; }
static uint64_t hashOf(const Bytes &b) {
  uint64_t h = 1469598103934665603ull;
  for (uint8_t c : b) h = (h ^ c) * 1099511628211ull;
  return h;
}
struct FlashPart { uint8_t type, sub; uint32_t off, size; std::string name; };
static std::vector<FlashPart> parts(const Bytes &b, size_t o) {
  std::vector<FlashPart> r;
  for (; isTable(b, o); o += 32) {
    char n[17] = {0};
    memcpy(n, &b[o + 12], 16);
    r.push_back({b[o + 2], b[o + 3], rd32(b, o + 4), rd32(b, o + 8), n});
  }
  return r;
}
static const char *chipName(int id) {
  switch (id) {
  case 0: return "ESP32"; case 2: return "ESP32-S2"; case 5: return "ESP32-C3"; case 9: return "ESP32-S3";
  case 12: return "ESP32-C2"; case 13: return "ESP32-C6"; case 16: return "ESP32-H2"; case 18: return "ESP32-P4"; case 20: return "ESP32-C61"; case 23: return "ESP32-C5";
  }
  return "a different chip";
}
static bool firstOf(std::initializer_list<fs::path> l, Bytes &out) {
  std::error_code e;
  for (auto &p : l) if (fs::is_regular_file(p, e) && readFile(p, out)) return true;
  return false;
}

// In the order of model.h: the id in the image header, and where the bootloader goes
static const struct { int id; uint32_t boot; } IMG[] = {{9, 0}, {5, 0}, {0, 0x1000}, {13, 0}, {16, 0}, {23, 0x2000}};

int imageChip(const fs::path &bin, std::string *other) {
  std::ifstream f(bin, std::ios::binary);
  Bytes h(0x2010);
  f.read((char *)h.data(), h.size());
  if (f.gcount() < 16) return -1;
  // A full flash image starts with empty space on chips whose bootloader sits further in
  for (uint32_t at : {0u, 0x1000u, 0x2000u}) if (at + 16 <= (size_t)f.gcount() && h[at] == 0xE9) {
    int id = h[at + 12] | h[at + 13] << 8;
    for (int i = 0; i < 6; i++) if (IMG[i].id == id && (!at || IMG[i].boot == at)) return i;
    if (other) *other = chipName(id);
    return -1;
  }
  return -1;
}

FlashResult buildFlash(int which, const char *suffix, const fs::path &bin, const fs::path &assets, const fs::path &flash, const fs::path &sig) {
  FlashResult r;
  Bytes in, img; const uint32_t bootAt = IMG[which].boot;
  auto fail = [&](std::string s) { r.error = s; return r; };
  if (!readFile(bin, in)) return fail("Can't read that file.");
  bool whole = isTable(in, 0x8000) && in[bootAt] == 0xE9;
  if (in.size() < 1024 || (in[0] != 0xE9 && !whole)) {
    if (isTable(in, 0)) return fail("That's the partition table, not the firmware. Choose the main .bin (or the .merged.bin).");
    return fail("That isn't an ESP32 firmware .bin. If it was copied from a chip with flash encryption on, it can't be run.");
  }
  uint32_t hd = whole ? bootAt : 0; int chip = in[hd + 12] | in[hd + 13] << 8;
  if (chip != IMG[which].id) return fail(std::string("This firmware was built for ") + chipName(chip) + ", not the " + chipName(IMG[which].id) + ".");

  if (whole) {
    img = in;
    r.note = "Full flash image.";
  } else if (!isApp(in, 0)) {
    return fail("That looks like the bootloader, not the firmware. Choose the main .bin (or the .merged.bin).");
  } else {
    // App only: find the bootloader and partition table that were built with it.
    fs::path dir = bin.parent_path();
    std::string stem = U(bin.stem());
    Bytes boot, table;
    bool own = firstOf({dir / P(stem + ".bootloader.bin"), dir / "bootloader.bin", dir / "bootloader" / "bootloader.bin"}, boot) &&
               firstOf({dir / P(stem + ".partitions.bin"), dir / "partitions.bin", dir / "partition_table" / "partition-table.bin"}, table) &&
               !boot.empty() && boot[0] == 0xE9 && isTable(table, 0);
    if (!own && !(readFile(assets / (std::string("bootloader") + suffix + ".bin"), boot) && readFile(assets / (std::string("partitions") + suffix + ".bin"), table)))
      return fail("The app's own bootloader files are missing. Unzip the whole folder again.");
    r.note = own ? std::string("App image, with the bootloader and partitions found next to it.")
                 : std::string(which ? "App image only, so a standard bootloader and 4 MB partition layout are used." : "App image only, so a standard bootloader and 16 MB partition layout are used.");
    img.assign(0x10000, 0xFF);
    if (boot.size() > 0x8000 - bootAt || table.size() > 0x1000) return fail("The bootloader or partition table next to this file is damaged.");
    memcpy(&img[bootAt], boot.data(), boot.size());
    memcpy(&img[0x8000], table.data(), table.size());
    uint32_t at = 0, room = 0, ota = 0;
    for (auto &p : parts(img, 0x8000)) {
      if (p.type == 0 && !at) { at = p.off; room = p.size; }
      if (p.type == 1 && p.sub == 0) ota = p.off;
    }
    if (!at) return fail("The partition table next to this file has no space for an app.");
    if (in.size() > room) return fail("The firmware is bigger than its app partition.");
    if (img.size() < at + in.size()) img.resize(at + in.size(), 0xFF);
    memcpy(&img[at], in.data(), in.size());
    Bytes b0;
    if (ota && readFile(assets / "boot_app0.bin", b0) && ota + b0.size() <= img.size()) memcpy(&img[ota], b0.data(), b0.size());
  }

  // Flash chip size: what the bootloader header says, or enough to hold the image.
  static const size_t sizes[] = {1, 2, 4, 8, 16, 32};
  size_t mb = std::min<size_t>(img[bootAt + 3] >> 4, 5), need = 2;
  need = std::max<size_t>(2, sizes[mb]);
  for (auto &p : parts(img, 0x8000)) while (need < 32 && (need << 20) < (size_t)p.off + p.size) need *= 2;
  while (need < 32 && (need << 20) < img.size()) need *= 2;
  if (need > 16) return fail("This firmware expects a 32 MB flash chip. The emulator supports up to 16 MB.");
  img.resize(need << 20, 0xFF);

  // Same firmware as last time: keep the flash exactly as it was left.
  char id[40];
  snprintf(id, sizeof id, "%016llx", (unsigned long long)hashOf(img));
  Bytes old, os;
  bool haveOld = readFile(flash, old) && old.size() == img.size();
  if (haveOld && readFile(sig, os) && std::string(os.begin(), os.end()) == id) { r.ok = true; return r; }
  // New build: like flashing real hardware, saved settings and files survive.
  if (haveOld && !memcmp(&old[0x8000], &img[0x8000], 0xC00)) {
    for (auto &p : parts(img, 0x8000)) {
      if (p.type != 1 || p.sub == 0 || (size_t)p.off + p.size > img.size()) continue;
      bool blank = true;
      for (uint32_t i = 0; i < p.size && blank; i++) blank = img[p.off + i] == 0xFF;
      if (blank) memcpy(&img[p.off], &old[p.off], p.size);
    }
  }
  if (!writeFile(flash, img) || !writeFile(sig, Bytes(id, id + strlen(id)))) return fail("Can't write to the app's data folder. Is the disk full?");
  r.ok = true;
  return r;
}
