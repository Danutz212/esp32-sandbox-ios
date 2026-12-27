#include "util.h"
#include <cstdio>
#include <cstring>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#endif
extern "C" {
#include "ff.h"
#include "diskio.h"
}
static FILE *g_f;
static uint64_t g_size;
#ifdef _WIN32
#define seek64 _fseeki64
#else
#define seek64 fseeko
#endif
extern "C" {
DSTATUS disk_initialize(BYTE) { return g_f ? 0 : STA_NOINIT; }
DSTATUS disk_status(BYTE) { return g_f ? 0 : STA_NOINIT; }
DRESULT disk_read(BYTE, BYTE *b, LBA_t s, UINT n) {
  if (seek64(g_f, (int64_t)s * 512, SEEK_SET)) return RES_ERROR;
  size_t got = fread(b, 1, n * 512, g_f);
  if (got < n * 512) memset(b + got, 0, n * 512 - got);
  return RES_OK;
}
DRESULT disk_write(BYTE, const BYTE *b, LBA_t s, UINT n) {
  if (seek64(g_f, (int64_t)s * 512, SEEK_SET)) return RES_ERROR;
  return fwrite(b, 512, n, g_f) == n ? RES_OK : RES_ERROR;
}
DRESULT disk_ioctl(BYTE, BYTE c, void *p) {
  if (c == GET_SECTOR_COUNT) *(LBA_t *)p = g_size / 512;
  if (c == GET_BLOCK_SIZE) *(DWORD *)p = 1;
  if (c == CTRL_SYNC) fflush(g_f);
  return RES_OK;
}
}
static FILE *createImg(const fs::path &p) {
#ifdef _WIN32
  return _wfopen(p.c_str(), L"w+b");
#else
  return fopen(p.c_str(), "w+b");
#endif
}
struct Seen { uint64_t size; uint32_t when, at; bool operator==(const Seen &) const = default; };
static std::map<std::string, Seen> g_seen_files;
static Seen seenOf(const std::string &s, const FILINFO &i) {
  FIL f; uint32_t at = 0;
  if (f_open(&f, s.c_str(), FA_READ) == FR_OK) { at = f.obj.sclust; f_close(&f); }
  return {i.fsize, (uint32_t)i.fdate << 16 | i.ftime, at};
}
static void noteDir(const std::string &from, int depth) {
  DIR d; FILINFO i;
  if (depth > 16 || f_opendir(&d, from.empty() ? "/" : from.c_str()) != FR_OK) return;
  while (f_readdir(&d, &i) == FR_OK && i.fname[0]) {
    std::string s = from + "/" + i.fname;
    if (i.fattrib & AM_DIR) noteDir(s, depth + 1); else g_seen_files[s] = seenOf(s, i);
  }
  f_closedir(&d);
}
uint64_t folderStamp(const fs::path &folder) {
  std::error_code ec; uint64_t h = 1;
  for (auto &e : fs::recursive_directory_iterator(folder, ec)) {
    uint64_t x = std::hash<std::string>()(U(e.path()));
    if (e.is_regular_file(ec)) x = x * 31 + e.file_size(ec) * 7 + (uint64_t)e.last_write_time(ec).time_since_epoch().count();
    h += x * 1099511628211ull;
  }
  return h;
}
static bool putDir(const fs::path &d, const std::string &to, std::string &err) {
  std::error_code ec;
  for (auto &e : fs::directory_iterator(d, ec)) {
    std::string t = to + "/" + U(e.path().filename());
    if (e.is_directory(ec)) {
      FRESULT r = f_mkdir(t.c_str());
      if (r != FR_OK && r != FR_EXIST) { err = "Can't copy folder " + t; return false; }
      if (!putDir(e.path(), t, err)) return false;
    } else if (e.is_regular_file(ec)) {
      Bytes b; FIL f; UINT w = 0;
      if (!readFile(e.path(), b)) { err = "Can't read " + U(e.path()); return false; }
      if (f_open(&f, t.c_str(), FA_CREATE_ALWAYS | FA_WRITE) != FR_OK) { err = "Can't copy " + t + " to the card"; return false; }
      FRESULT r = b.empty() ? FR_OK : f_write(&f, b.data(), (UINT)b.size(), &w);
      f_close(&f);
      if (r != FR_OK || w != b.size()) { err = "The SD card is full at " + t; return false; }
    }
  }
  return true;
}
bool sdBuild(const fs::path &folder, const fs::path &img, std::string &err) {
  std::error_code ec;
  fs::create_directories(folder, ec);
  uint64_t sum = 0;
  for (auto &e : fs::recursive_directory_iterator(folder, ec)) if (e.is_regular_file(ec)) sum += e.file_size(ec) + 4096;
  g_size = 256ull << 20;
  while (g_size < sum * 2 && g_size < (8ull << 30)) g_size *= 2;
  if (sum > g_size - (64ull << 20)) { err = "The SD folder is too big (limit about 8 GB)."; return false; }
  g_f = createImg(img);
  if (!g_f) { err = "Can't create the SD card image."; return false; }
  // Extend without writing the zeros
  seek64(g_f, (int64_t)g_size - 1, SEEK_SET); fputc(0, g_f); fflush(g_f);
  static BYTE work[65536];
  MKFS_PARM opt = {FM_FAT32 | FM_SFD, 2, 0, 0, 0};
  static FATFS ff;
  bool ok = f_mkfs("", &opt, work, sizeof work) == FR_OK && f_mount(&ff, "", 1) == FR_OK;
  if (!ok) err = "Can't format the SD card image.";
  if (ok) ok = putDir(folder, "", err);
  g_seen_files.clear();
  if (ok) noteDir("", 0);
  f_mount(nullptr, "", 0);
  fclose(g_f); g_f = nullptr;
  return ok;
}
static bool safeName(const char *n) {
  std::string s = n;
  return !s.empty() && s != "." && s != ".." && s.find_first_of("/\\:*?\"<>|") == std::string::npos;
}
static void getDir(const std::string &from, const fs::path &to, int &n, std::string &err, int depth, bool live) {
  DIR d; FILINFO i;
  if (depth > 16 || f_opendir(&d, from.empty() ? "/" : from.c_str()) != FR_OK) return;
  while (f_readdir(&d, &i) == FR_OK && i.fname[0]) {
    if (!safeName(i.fname) || !strcmp(i.fname, "System Volume Information")) continue;
    std::string s = from + "/" + i.fname;
    fs::path t = to / P(i.fname);
    std::error_code ec;
    if (i.fattrib & AM_DIR) { fs::create_directories(t, ec); getDir(s, t, n, err, depth + 1, live); continue; }
    if (live) {
      Seen now = seenOf(s, i); auto k = g_seen_files.find(s);
      if (k != g_seen_files.end() && k->second == now) continue;
      if (i.fsize == 0) continue;                              // probably still being written
      g_seen_files[s] = now;
    }
    Bytes b, old; FIL f; UINT r = 0;
    if (f_open(&f, s.c_str(), FA_READ) != FR_OK) continue;
    b.resize((size_t)f_size(&f));
    FRESULT fr = b.empty() ? FR_OK : f_read(&f, b.data(), (UINT)b.size(), &r);
    f_close(&f);
    if (fr != FR_OK || r != b.size()) { err = "Couldn't read " + s + " back from the card."; continue; }
    if (fs::is_regular_file(t, ec) && fs::file_size(t, ec) == b.size() && readFile(t, old) && old == b) continue;
    if (writeFile(t, b)) n++; else err = "Couldn't save " + U(t);
  }
  f_closedir(&d);
}
int sdSyncBack(const fs::path &img, const fs::path &folder, std::string &err, bool live) {
  std::error_code ec;
  g_size = fs::file_size(img, ec);
  if (ec) return 0;
#ifdef _WIN32
  g_f = _wfopen(img.c_str(), L"rb");
#else
  g_f = fopen(img.c_str(), "rb");
#endif
  if (!g_f) return 0;
  static FATFS ff;
  int n = 0;
  if (f_mount(&ff, "", 1) == FR_OK) getDir("", folder, n, err, 0, live);
  else if (!live) err = "The firmware left the SD card unreadable, so nothing was copied back.";
  f_mount(nullptr, "", 0);
  fclose(g_f); g_f = nullptr;
  return n;
}
