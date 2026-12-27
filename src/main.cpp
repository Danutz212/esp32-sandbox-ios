#include <sstream>
#include "util.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <array>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#endif

static const char *TITLE = "Esp32 Sandbox";
static const char *SITE = "https://danutz-diy.com";
static fs::path g_base, g_home, g_sdDir;
static Emu g_emu;
static fs::path g_bin;
static fs::file_time_type g_binTime;
static std::string g_msg; static bool g_msgBad = false;
static bool g_sdRunning = false; static uint64_t g_sdStamp = 0;
static std::atomic<float> a_freq{0}, a_vol{0}, a_mix{0};
static int g_bind = -1; static bool g_showSettings = false, g_wantReset = false, g_freeze = false;
static bool g_toBench = false; static bool g_phone = false;                                     // fingers and a small screen: see phone.h
static bool g_held = false;                                      // a button on the reset pin keeps the chip stopped

static const ImU32 INK = IM_COL32(38, 40, 44, 255), SHELL = IM_COL32(222, 219, 210, 255), SHELL_LO = IM_COL32(190, 186, 175, 255),
                   KEY = IM_COL32(62, 65, 71, 255), KEY_DN = IM_COL32(116, 87, 255, 255), PAPER = IM_COL32(245, 243, 238, 255);

static void say(std::string s, bool bad = false) {
  if (g_phone) for (auto &[a, b] : {std::pair<std::string, std::string>{"The Wiring tab", "Checks, under Pins,"}, {"See the Wiring tab", "See Checks, under Pins"}, {"click the antenna", "tap the antenna on the bench"}, {" Press Power on.", " Tap the power button."}, {"Press Reset", "Tap reset"}}) if (size_t k = s.find(a); k != std::string::npos) s.replace(k, a.size(), b);
  g_msg = s; g_msgBad = bad;
}

static void audioCb(void *, Uint8 *out, int len) {
  static double ph = 0; static float v = 0;
  float *o = (float *)out; int n = len / 4;
  float f = a_freq, t = f > 0 ? a_vol.load() : 0; static float lf = 440;
  if (f > 0) lf = f;
  for (int i = 0; i < n; i++) {
    v += (t - v) * 0.01f;
    ph += lf / 48000.0; ph -= std::floor(ph);
    o[i] = (ph < 0.5 ? 1.f : -1.f) * v * 0.25f;
  }
  // The I2S amplifier: starts with a little in hand, then follows the firmware's pace
  static bool on = false; static double at = 0; static float last = 0;
  std::lock_guard<std::mutex> k(g_emu.pm); auto &b = g_emu.pcm; int rate = g_emu.pcmRate; float vol = a_mix;
  if (rate > 0 && b.size() > (size_t)rate / 2) { b.erase(b.begin(), b.end() - rate / 8); at = 0; }   // far behind: catch up
  if (!on && rate > 0 && b.size() > (size_t)rate / 7) on = true;
  double fill = rate > 0 ? b.size() / (double)rate : 0, step = rate / 48000.0 * (1 + std::clamp((fill - .14) * .1, -.004, .004));
  for (int i = 0; i < n; i++) {
    float x = last * .995f;
    if (on) { size_t j = (size_t)at; if (j + 1 >= b.size()) { on = false; at = (double)b.size(); } else { float f = (float)(at - j); x = (b[j] * (1 - f) + b[j + 1] * f) / 32768.f; at += step; } }
    last = x; o[i] = std::clamp(o[i] + x * vol, -1.f, 1.f);
  }
  size_t used = std::min((size_t)at, b.size()); b.erase(b.begin(), b.begin() + used); at = on ? at - used : 0;
}

#include "model.h"
#include "plat.h"

static fs::path qemuExe() {
#ifdef _WIN32
  return g_base / "emulator" / (std::string(g_p.chip().exe) + ".exe");
#else
  std::string x = g_p.chip().exe; x = x.substr(x.rfind('-') + 1);
  if (const char *e = getenv("ESP_ENGINE")) return fs::path(e) / ("libesp-" + x + ".so");   // the emulator as a library
#ifdef ESP_IOS
  return g_base / "Frameworks" / ("libesp-" + x + ".dylib");
#endif
  const char *q = getenv("ESP_QEMU"); return fs::path(q ? q : "/home/claude/qemu/build") / g_p.chip().exe;
#endif
}

static void powerOff(bool quiet = false) {
  bool was = g_emu.alive() || g_emu.running;
  g_emu.stop();
  if (was && g_sdRunning) {
    std::string err;
    int n = sdSyncBack(g_dir / "sd.img", g_sdDir, err);
    if (!err.empty()) say(err, true);
    else if (!quiet) say(n ? "Powered off. " + std::to_string(n) + " file(s) from the SD card were saved to the sdcard folder." : "Powered off.");
  } else if (!quiet) say("Powered off.");
  g_sdRunning = false; g_dirty = false;
  for (auto &p : g_p.parts) p.sent = -1;
}

static void powerOn() {
  if (g_bin.empty()) { say("Open a firmware .bin first.", true); return; }
  powerOff(true);
  if (g_msgBad) g_msg.clear();
  std::error_code ec;
  g_binTime = fs::last_write_time(g_bin, ec);
  auto &c = g_p.chip(); auto &b = g_p.b();
  auto r = buildFlash(b.chip, c.file, g_bin, g_base / "assets", g_dir / "flash.bin", g_dir / "flash.id");
  if (!r.ok) { say(r.error, true); return; }
  std::string err; Launch l; l.machine = c.machine;
  Part *card = find(P_SD); l.sd = card && card->v["card"] && card->pin[3] >= 0 && card->pin[3] < 49;
  if (l.sd && !sdBuild(g_sdDir, g_dir / "sd.img", err)) { say(err, true); return; }
  if (b.chip == S3 || b.chip == ESP32) { l.psramMb = g_p.v["psram_mb"]; l.octal = b.chip == S3 && l.psramMb && g_p.v["psram_octal"]; }
  l.wifi = b.chip == S3 || b.chip == C3 || b.chip == ESP32; l.internet = g_p.v["internet"];
  for (auto x : refs()) if (auto k = sigOf(x).prop) l.props.push_back({k, std::to_string(enginePin(x))});
  if (Part *s = find(P_LCD)) { for (auto k : {"width", "height", "xoff", "yoff"}) l.props.push_back({k, std::to_string(s->v[k])}); for (auto k : {"bgr", "invert", "bl_active_low"}) l.props.push_back({k, s->v[k] ? "on" : "off"});
    auto &q = screenInfo(s->type); l.props.push_back({"lcd_ctl", std::to_string(q.ctl)}); l.props.push_back({"lcd_gw", std::to_string(q.gw)}); l.props.push_back({"lcd_gh", std::to_string(q.gh)}); if (q.mx) l.props.push_back({"lcd_mx", "on"}); if (q.my) l.props.push_back({"lcd_my", "on"}); }
  if (Part *s = find(P_OLED)) { l.props.push_back({"oled_addr", std::to_string(s->v["oled_addr"])}); l.props.push_back({"oled_sh1106", s->type == P_OLED13 ? "on" : "off"}); if (s->type == P_OLED91) l.props.push_back({"oled_h", "32"}); }
  if (g_p.b().chip == ESP32 && g_p.b().mini) { l.props.push_back({"rgb_data", "2"}); l.props.push_back({"rgb_clk", "12"}); }   // TinyPICO: APA102
  for (auto f : c.roms) fs::copy_file(g_base / "assets" / f, g_dir / f, fs::copy_options::overwrite_existing, ec);
  if (!g_emu.start(l, qemuExe(), g_dir, err)) { say(err, true); return; }
  g_sdRunning = l.sd; g_sdStamp = folderStamp(g_sdDir); g_ranWith = wiringId();
  say(r.note.empty() ? "Running." : "Running. " + r.note);
}

static void openFor(int chip, bool demo, bool mini = false);
static void partsDrive();
static void openParts();
static void openBin(const fs::path &p) {
  std::error_code ec; std::string other;
  if (!fs::is_regular_file(p, ec)) { say("Can't find " + U(p), true); return; }
  int c = imageChip(p, &other);                                // a .bin for another chip opens a project with that chip
  if (c < 0 && !other.empty()) { say("This firmware is for " + other + ", which can't be simulated yet. The ESP32, S3, C3, C5, C6 and H2 can.", true); return; }
  bool mini = U(p.filename()).find("mini_demo") != std::string::npos;   // that demo is wired for the thumb-sized board
  if (c == S3 && U(p.filename()).find("parts_demo") != std::string::npos) openParts();
  else if (c >= 0 && mini && miniOf(c) != g_p.board) openFor(c, false, true);
  else if (c >= 0 && g_p.b().mini && (U(p.filename()).rfind("any_demo", 0) == 0 || U(p.filename()).rfind("handheld_test", 0) == 0)) openFor(c, U(p.filename())[0] == 'a');   // and these for the dev boards
  else if (c == S3 && g_p.name == "Parts demo" && U(p.filename()).rfind("handheld_test", 0) == 0) openFor(c, false);
  else if (c >= 0 && c != g_p.b().chip) openFor(c, U(p.filename()).find("any_demo") != std::string::npos);
  g_bin = fs::absolute(p, ec); g_p.bin = U(g_bin);
  if (g_phone && p.parent_path() != g_dir) {                     // kept with the project: where a phone's apps live changes with every update
    std::string stem = U(p.stem()); for (auto &e : fs::directory_iterator(g_dir, ec)) if (e.path().extension() == ".bin" && U(e.path().filename()).find("rom") == std::string::npos && e.path().filename() != "flash.bin") fs::remove(e.path(), ec);
    for (auto &e : fs::directory_iterator(p.parent_path(), ec)) if (e.path() == p || U(e.path().filename()).rfind(stem + ".", 0) == 0) fs::copy_file(e.path(), g_dir / e.path().filename(), fs::copy_options::overwrite_existing, ec);
    if (!fs::exists(g_dir / p.filename(), ec)) fs::copy_file(p, g_dir / p.filename(), ec);
    g_bin = g_dir / p.filename(); g_p.bin = U(p.filename());
  }
  saveProject();
  powerOn();
}

static void pickBin(SDL_Window *) {
  if (g_phone) { platPick(); return; }
#ifdef _WIN32
  wchar_t f[4096] = L"";
  OPENFILENAMEW o{};
  o.lStructSize = sizeof o; o.lpstrFile = f; o.nMaxFile = 4096; o.hwndOwner = GetActiveWindow();
  o.lpstrFilter = L"ESP32 firmware (*.bin)\0*.bin\0All files\0*.*\0"; o.lpstrTitle = L"Open firmware";
  o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
  if (GetOpenFileNameW(&o)) openBin(f);
#endif
}
static void openWeb(int port) { if (g_phone) { platWeb("http://127.0.0.1:" + std::to_string(port) + "/"); return; } SDL_OpenURL(("http://127.0.0.1:" + std::to_string(port) + "/").c_str()); }
static void openFolder(const fs::path &p) {
  std::error_code ec; fs::create_directories(p, ec);
  if (g_phone) SDL_OpenURL(("shareddocuments://" + U(p)).c_str());   // the Files app
#ifdef _WIN32
  ShellExecuteW(nullptr, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
}


// Where to save a picture: asks for the name, starting in Downloads
static fs::path askPicture(const std::string &name) {
  std::string n; for (char c : name) n += strchr("\\/:*?\"<>|", c) ? '-' : c;
  n += " schematic.png";
  if (g_phone) return fs::temp_directory_path() / P(n);          // then it goes to the share sheet
#ifdef _WIN32
  std::wstring w = P(n).wstring(); PWSTR dl = nullptr; std::wstring dir;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &dl))) dir = dl;
  CoTaskMemFree(dl);
  std::vector<wchar_t> f(4096); std::wstring start = dir.empty() ? w : dir + L"\\" + w; wcsncpy(f.data(), start.c_str(), f.size() - 1);
  OPENFILENAMEW o{};
  o.lStructSize = sizeof o; o.lpstrFile = f.data(); o.nMaxFile = (DWORD)f.size(); o.hwndOwner = GetActiveWindow(); o.lpstrInitialDir = dir.empty() ? nullptr : dir.c_str();
  o.lpstrFilter = L"PNG picture (*.png)\0*.png\0"; o.lpstrDefExt = L"png"; o.lpstrTitle = L"Save picture of the schematic";
  o.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
  return GetSaveFileNameW(&o) ? fs::path(f.data()) : fs::path();
#else
  return fs::path("/tmp") / n;
#endif
}

// ----------------------------------------------------------- device view

static void arrow(ImDrawList *d, ImVec2 c, int dir, float r, ImU32 col) {
  static const float a[4] = {-1.5708f, 1.5708f, 3.14159f, 0};
  ImVec2 p[3];
  for (int i = 0; i < 3; i++) p[i] = {c.x + r * cosf(a[dir] + i * 2.0944f), c.y + r * sinf(a[dir] + i * 2.0944f)};
  d->AddTriangleFilled(p[0], p[1], p[2], col);
}


static SDL_Renderer *g_ren;
struct Scr { SDL_Texture *tex = nullptr; int w = 0, h = 0; uint64_t seen = 0; int look = -1; };   // w, h: after turning
static Scr g_scr[2];
static void updateScreens() {
  static std::vector<uint16_t> f, o;
  for (int n = 0; n < 2; n++) {
    auto &S = g_scr[n]; Part *p = find(n ? P_OLED : P_LCD); int w, h, q = p ? p->v["turn"] & 3 : 0, k = p && n ? p->v["color"] : 0;
    {
      std::lock_guard<std::mutex> l(g_emu.m); auto &F = g_emu.frame[n];
      if (F.no == S.seen && S.look == q * 8 + k) continue;
      S.seen = F.no; S.look = q * 8 + k;
      if (!F.w || !p) { S.w = S.h = 0; continue; }
      f = F.px; w = F.w; h = F.h;
    }
    if (n) {   // white, blue, or the two-tone panel with its top 16 rows in yellow
      const uint16_t W = 0xE7BF, B = 0x5E7F, Y = 0xFEC8;
      for (int i = 0; i < w * h; i++) f[i] = !f[i] ? 0 : k == 0 ? W : k == 1 ? B : i / w < 16 ? Y : B;
    }
    int ow = q & 1 ? h : w, oh = q & 1 ? w : h;
    const int Z = 4;                                           // drawn 4x larger, then smoothed down, so pixels stay crisp at any size
    o.resize(w * h * Z * Z);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {  // q quarter turns counter-clockwise
      int X = q == 0 ? x : q == 1 ? y : q == 2 ? w - 1 - x : h - 1 - y, Y = q == 0 ? y : q == 1 ? w - 1 - x : q == 2 ? h - 1 - y : x;
      uint16_t c = f[y * w + x], *t = &o[(Y * Z) * (ow * Z) + X * Z];
      for (int a = 0; a < Z; a++, t += ow * Z) for (int b = 0; b < Z; b++) t[b] = c;
    }
    int tw = 0, th = 0; if (S.tex) SDL_QueryTexture(S.tex, nullptr, nullptr, &tw, &th);
    if (tw != ow * Z || th != oh * Z) { if (S.tex) SDL_DestroyTexture(S.tex); S.tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, ow * Z, oh * Z); SDL_SetTextureScaleMode(S.tex, SDL_ScaleModeLinear); }
    SDL_UpdateTexture(S.tex, nullptr, o.data(), ow * Z * 2); S.w = ow; S.h = oh;
  }
}

static void padShape(ImDrawList *d, Part &p, ImVec2 c, ImVec2 half, float round, int dir, float s, ImFont *font) {
  ImGui::SetCursorScreenPos({c.x - half.x, c.y - half.y}); ImGui::PushID(p.uid);
  ImGui::InvisibleButton("pad", {half.x * 2, half.y * 2}, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
  bool hov = ImGui::IsItemHovered(); p.mouse = ImGui::IsItemActive() && ImGui::IsMouseDown(0);
  if (hov && ImGui::IsMouseClicked(1)) p.latch = !p.latch;
  if (hov && !p.mouse) ImGui::SetTooltip("%s on %s\nKeyboard: %s\nRight-click to hold down", p.name.c_str(), pinAt(p.pin[0]).c_str(), p.key.empty() ? "none" : p.key.c_str());
  ImGui::PopID();
  bool dn = p.down(); float o = dn ? 0 : 3 * s;
  d->AddRectFilled({c.x - half.x, c.y - half.y + 3 * s}, {c.x + half.x, c.y + half.y + 3 * s}, INK, round);
  d->AddRectFilled({c.x - half.x, c.y - half.y + 3 * s - o}, {c.x + half.x, c.y + half.y + 3 * s - o}, p.pin[0] < 0 ? SHELL_LO : dn ? KEY_DN : hov ? IM_COL32(82, 86, 93, 255) : KEY, round);
  if (dir >= 0) { arrow(d, {c.x, c.y + (dn ? 3 * s : 0)}, dir, 8 * s, PAPER); return; }
  float fs = (p.name.size() > 1 ? 12.5f : 20.f) * s; ImVec2 t = font->CalcTextSizeA(fs, 1e9f, 0, p.name.c_str());
  if (t.x > half.x * 2 - 8 * s) { fs *= (half.x * 2 - 8 * s) / t.x; t = font->CalcTextSizeA(fs, 1e9f, 0, p.name.c_str()); }
  d->AddText(font, fs, {c.x - t.x / 2, c.y - t.y / 2 + 3 * s - o}, PAPER, p.name.c_str());
}

// The parts as a finished gadget: screens in the middle, direction and face buttons at the sides, the rest below
static void drawDevice(ImVec2 org, ImVec2 size, ImFont *big, ImFont *body) {
  ImDrawList *d = ImGui::GetWindowDrawList(); bool run = g_emu.running;
  auto btn = [&](const char *n) -> Part * { for (auto &p : g_p.parts) if (p.type == P_BUTTON && p.name == n) return &p; return nullptr; };
  Part *dp[4] = {btn("UP"), btn("DOWN"), btn("LEFT"), btn("RIGHT")}, *fc[4] = {btn("A"), btn("B"), btn("X"), btn("Y")};
  bool pad = dp[0] && dp[1] && dp[2] && dp[3], face = fc[0] && fc[1]; std::vector<Part *> rest;
  for (auto &p : g_p.parts) if (p.type == P_BUTTON) { bool used = false; for (int i = 0; i < 4; i++) used |= (pad && dp[i] == &p) || (face && fc[i] == &p); if (!used) rest.push_back(&p); }
  Part *sc[2] = {find(P_LCD), find(P_OLED)}; bool two = sc[0] && sc[1];
  const float side = pad || face ? 205 : 40, mid = two ? 620 : 490, W = side * 2 + mid, H = rest.empty() ? 400 : 440;
  float s = std::min(size.x / W, size.y / H); ImVec2 o = {org.x + (size.x - W * s) / 2, org.y + (size.y - H * s) / 2};
  auto to = [&](float x, float y) { return ImVec2(o.x + x * s, o.y + y * s); };
  d->AddRectFilled(to(6, 14), to(W - 6, H - 2), IM_COL32(0, 0, 0, 70), 60 * s); d->AddRectFilled(to(6, 6), to(W - 6, H - 10), SHELL_LO, 60 * s); d->AddRectFilled(to(6, 6), to(W - 6, H - 20), SHELL, 60 * s);
  int bl[2]; { std::lock_guard<std::mutex> l(g_emu.m); bl[0] = litBy(g_emu.bright[0]); bl[1] = g_emu.bright[1]; }
  float boxH = rest.empty() ? 330 : 312, px = ImGui::GetIO().DisplayFramebufferScale.x;
  for (int n = 0; n < 2; n++) if (sc[n]) {
    int t = sc[n]->v["turn"] & 1, nw = n ? 128 : sc[n]->v["width"], nh = n ? sc[n]->type == P_OLED91 ? 32 : 64 : sc[n]->v["height"]; if (t) std::swap(nw, nh);
    float bw = two ? (n ? 200 : 380) : 450, k = std::min((bw - 32) / nw, (boxH - 32) / nh) * s; if (k * px >= 2) k = std::floor(k * px) / px;
    ImVec2 c = to(side + (two ? (n ? 510 : 200) : mid / 2), 22 + boxH / 2), h = {nw * k / 2, nh * k / 2}; c.x = std::floor(c.x); c.y = std::floor(c.y); float m = 15 * s;
    d->AddRectFilled({c.x - h.x - m, c.y - h.y - m}, {c.x + h.x + m, c.y + h.y + m}, INK, 13 * s); d->AddRectFilled({c.x - h.x, c.y - h.y}, {c.x + h.x, c.y + h.y}, IM_COL32(8, 9, 11, 255));
    if (run && g_scr[n].tex && g_scr[n].w && bl[n] > 0) { int g = (int)(255 * std::pow(bl[n] / 255.f, 0.55f)); d->AddImage((ImTextureID)(intptr_t)g_scr[n].tex, {c.x - h.x, c.y - h.y}, {c.x + h.x, c.y + h.y}, {0, 0}, {1, 1}, IM_COL32(g, g, g, 255)); }
    if (run && !n && screenInfo(sc[0]->type).touch) { ImGui::SetCursorScreenPos({c.x - h.x, c.y - h.y}); ImGui::InvisibleButton("touch", {h.x * 2, h.y * 2}); static bool was = false; bool dn = ImGui::IsItemActive(); if (dn || was) { ImVec2 m = ImGui::GetIO().MousePos; float X = std::clamp((m.x - c.x) / (2 * h.x) + .5f, 0.f, 1.f), Y = std::clamp((m.y - c.y) / (2 * h.y) + .5f, 0.f, 1.f); int q = sc[0]->v["turn"] & 3; ImVec2 uv = q == 0 ? ImVec2(X, Y) : q == 1 ? ImVec2(1 - Y, X) : q == 2 ? ImVec2(1 - X, 1 - Y) : ImVec2(Y, 1 - X); g_emu.touch(dn, uv.x, uv.y); } was = dn; }
    if (!(run && g_scr[n].tex && g_scr[n].w && bl[n] > 0)) { const char *hint = !run ? g_held ? "In reset" : "Powered off" : n ? "Not started" : "Backlight is off"; float fs = std::min(16.f, nw * k / s / 7) * s; ImVec2 q = body->CalcTextSizeA(fs, 1e9f, 0, hint); d->AddText(body, fs, {c.x - q.x / 2, c.y - q.y / 2}, IM_COL32(150, 152, 158, 255), hint); }
  } else if (!sc[1 - n] && !n) { const char *t = "No screen on the bench"; ImVec2 q = body->CalcTextSizeA(16 * s, 1e9f, 0, t), c = to(W / 2, 22 + boxH / 2); d->AddText(body, 16 * s, {c.x - q.x / 2, c.y - q.y / 2}, INK, t); }
  const float CY = 185, R = 47; const ImVec2 off[4] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}}, ff[4] = {{1, 0}, {0, 1}, {0, -1}, {-1, 0}};   // A right, B bottom, X top, Y left
  if (pad) { d->AddRectFilled(to(103 - 21, CY - 21), to(103 + 21, CY + 24), INK, 3 * s); for (int i = 0; i < 4; i++) padShape(d, *dp[i], to(103 + off[i].x * R, CY + off[i].y * R), {24 * s, 24 * s}, 7 * s, i, s, big); }
  if (face) for (int i = 0; i < 4; i++) if (fc[i]) padShape(d, *fc[i], to(W - 103 + ff[i].x * R, CY + ff[i].y * R), {25 * s, 25 * s}, 25 * s, -1, s, big);
  bool large = !pad && !face; float bw = std::min(large ? 104.f : 96.f, (W - 120) / std::max<size_t>(1, rest.size()) - 12);
  for (size_t i = 0; i < rest.size(); i++) { static const char *ar[4] = {"UP", "DOWN", "LEFT", "RIGHT"}; int k = -1; for (int j = 0; j < 4; j++) if (rest[i]->name == ar[j]) k = j; float hh = large ? 23 : 14; padShape(d, *rest[i], to(W / 2 + (i - (rest.size() - 1) / 2.f) * (bw + 14), H - (large ? 62 : 52)), {bw / 2 * s, hh * s}, hh * s, k, s, large ? big : body); }
  if (find(P_BUZZER)) for (int i = 0; i < 5; i++) d->AddCircleFilled(to(W - 104 + (i - 2) * 16, face ? 318 : H - 44), 3.6f * s, a_freq > 0 ? KEY_DN : INK);
  d->AddCircleFilled(to(side > 100 ? 103 : 62, side > 100 ? 318 : H - 44), 5 * s, run ? IM_COL32(64, 168, 92, 255) : IM_COL32(150, 146, 136, 255));
}

// -------------------------------------------------------------------- panel

static std::string clean(const std::string &in) {            // drop colour codes and CRs
  std::string o; o.reserve(in.size());
  for (size_t i = 0; i < in.size(); i++) {
    unsigned char c = in[i];
    if (c == 27) { if (i + 1 < in.size() && in[i + 1] == '[') { i += 2; while (i < in.size() && !isalpha((unsigned char)in[i])) i++; } continue; }
    if (c == '\r' || (c < 32 && c != '\n' && c != '\t')) continue;
    o += c;
  }
  return o;
}
static void logView(const char *id, std::string &src, std::string &cache, size_t &len, float height, ImFont *mono) {
  {
    std::lock_guard<std::mutex> l(g_emu.m);
    if (src.size() != len) { len = src.size(); cache = clean(src); }
  }
  ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(7, 10, 30, 255));
  ImGui::BeginChild(id, {0, height}, ImGuiChildFlags_AlwaysUseWindowPadding);
  ImGui::PushFont(mono);
  bool end = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4;
  ImGui::PushTextWrapPos(0);
  const char *b = cache.data(), *e = b + cache.size();
  if (e - b > 60000) b = e - 60000;                            // plenty of history, always quick to draw
  if (b == e) { ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(140, 148, 190, 255)); ImGui::TextUnformatted("Nothing yet."); ImGui::PopStyleColor(); }
  else ImGui::TextUnformatted(b, e);
  ImGui::PopTextWrapPos();
  if (end) ImGui::SetScrollHereY(1);
  ImGui::PopFont();
  ImGui::EndChild();
  ImGui::PopStyleColor();
}

#include "router.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#define STB_IMAGE_WRITE_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../third/stb/stb_image_write.h"
#pragma GCC diagnostic pop
#include "bench.h"

// What the parts do to the pins: voltages from knobs, levels from switches
static void partsDrive() {
  std::map<int, int> dig, ana; static std::set<int> hadD, hadA; static uint32_t ir = 0;
  for (auto &p : g_p.parts) switch (p.type) {
    case P_POT: ana[p.pin[0]] = p.v["level"] * 33 / 10; break;
    case P_JOY: ana[p.pin[0]] = (int)(1650 * (1 + p.jx)); ana[p.pin[1]] = (int)(1650 * (1 + p.jy)); break;
    case P_ENC: { static std::map<int, std::pair<int, int>> set; auto now = std::make_pair(p.pin[0] * 64 + p.pin[1], g_emu.runId); if (set[p.uid] != now && p.pin[0] >= 0 && p.pin[1] >= 0 && p.pin[0] < 49 && p.pin[1] < 49) { uint8_t a[3] = {'D', (uint8_t)p.pin[0], 1}, b[3] = {'D', (uint8_t)p.pin[1], 1}; if (g_emu.tell(a, 3) && g_emu.tell(b, 3)) set[p.uid] = now; } break; }   // its own pull-ups; the emulator turns it
    case P_BAT: ana[p.pin[0]] = cellMv(p) / 2; if (p.pin[1] >= 0 && p.v["charging"] && p.v["level"] < 100) dig[p.pin[1]] = 0; break;
    case P_IRTX: { std::lock_guard<std::mutex> l(g_emu.m); if (ir != g_emu.irCount) { ir = g_emu.irCount; p.hot = (float)ImGui::GetTime() + .3f; } break; }
  }
  for (auto &p : g_p.parts) if (p.type == P_RES && p.v["job"]) if (Ref t = targetOf(p); t.ok()) {   // pull-ups and pull-downs on buttons
    auto &q = g_p.parts[t.part]; int g = pinOf(t); if (q.type == P_BUTTON || ((q.type == P_JOY || q.type == P_ENC) && t.sig == 2)) dig[g] = p.v["job"] == 1 && !(q.type == P_BUTTON ? q.down() : q.sw);
  }
  for (auto &p : g_p.parts) if (p.type == P_JOY || p.type == P_ENC) { int w = p.sw && p.pin[2] < 49 ? p.pin[2] : -1; if (w != p.swSent) { if (p.swSent >= 0) g_emu.pin(p.swSent, false); if (w >= 0) g_emu.pin(w, true); p.swSent = w; } }
  for (int g : hadA) if (!ana.count(g)) g_emu.analog(g, -1);
  for (int g : hadD) if (!dig.count(g)) g_emu.drive(g, 2);
  hadA.clear(); hadD.clear();
  for (auto &[g, v] : ana) if (g >= 0 && g < 49) { g_emu.analog(g, v); hadA.insert(g); }
  for (auto &[g, v] : dig) if (g >= 0 && g < 49) { g_emu.drive(g, v); hadD.insert(g); }
}


// ---------------------------------------------------------------- settings

static bool check(const char *label, int &v) { bool b = v; if (ImGui::Checkbox(label, &b)) { v = b; return true; } return false; }
static void pinCombo(Ref r) {
  int g = pinOf(r); auto lab = [&](int g) { std::string s = g < 0 ? "Not connected" : pinAt(g); if (g >= 0 && g < 49) for (auto u : usersOf(g)) if (!(u == r)) s += (canShare(u, r) ? "  with " : "  used by ") + title(u); return s; };
  ImGui::PushID(r.part * 16 + r.sig);
  if (ImGui::BeginCombo("##pin", lab(g).c_str(), ImGuiComboFlags_HeightLarge)) {
    if (ImGui::Selectable("Not connected", g < 0)) connect(r, -1);
    std::vector<int> l; for (auto &h : headers()) if (h.gpio < 49 && usable(h.gpio) && !(inputOnly(h.gpio) && sigOf(r).out)) l.push_back(h.gpio);
    std::sort(l.begin(), l.end());
    for (int x : l) { bool careful = pinNote(x).level > 0; if (careful) ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(240, 196, 110, 255)); if (ImGui::Selectable(lab(x).c_str(), x == g)) connect(r, x); if (careful) ImGui::PopStyleColor(); if (ImGui::IsItemHovered() && pinNote(x).t) ImGui::SetTooltip("%s", pinNote(x).t); }
    ImGui::Separator();
    for (auto &f : SPECIAL) if (onBoard(f.first)) {                // reset and supply pins, with what comes of it
      auto t = tie(r, f.first); t.t[0] = (char)toupper(t.t[0]); ImGui::PushStyleColor(ImGuiCol_Text, t.level == 2 ? IM_COL32(150, 152, 158, 255) : t.level ? IM_COL32(240, 196, 110, 255) : ImGui::GetColorU32(ImGuiCol_Text));
      if (ImGui::Selectable(pinAt(f.first).c_str(), f.first == g)) connect(r, f.first); ImGui::PopStyleColor(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", t.t.c_str());
    }
    ImGui::EndCombo();
  }
  ImGui::PopID();
}
static void setBoard(int n) {
  if (n == g_p.board) return;
  bool other = BOARD[n].chip != g_p.b().chip; remember(); powerOff(true); g_p.board = n;
  if (other) { g_bin.clear(); g_p.bin.clear(); std::error_code ec; fs::remove(g_dir / "flash.bin", ec); fs::remove(g_dir / "flash.id", ec); }
  ramOf(g_p); for (auto &p : g_p.parts) p.bend.clear(), p.tap.clear();
  for (auto &p : g_p.parts) for (size_t s = 0; s < p.pin.size(); s++) if (p.pin[s] >= 49 ? !onBoard(p.pin[s]) : other || !usable(p.pin[s])) p.pin[s] = -1;
  autoWireAll();
  if (!g_p.parts.empty()) tidy();
  g_sel.clear(); fitView(); int left = 0; for (auto &p : g_p.parts) left += !p.pin.empty() && p.pin[0] < 0;
  say(std::string("Now on the ") + BOARD[n].title + (left ? ". " + std::to_string(left) + (left > 1 ? " parts are" : " part is") + " not wired, because the board ran out of free pins." : ", with the parts wired to its free pins.")); changed();
}
static void settings(bool part = false) {                        // part: only the part that is selected
  ImGui::BeginChild("set", {0, 0});
  auto shape = [] { Project q = g_p; q.v.clear(); return pack(q); };
  static bool editing = false; std::string before = shape(), whole = pack(g_p); size_t undos = g_undo.size();
  auto row = [](const char *l) { ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(l); ImGui::TableNextColumn(); ImGui::SetNextItemWidth(-1); };
  auto table = [](const char *id) { bool r = ImGui::BeginTable(id, 2); if (r) { ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch, .75f); ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch, 1.25f); } return r; };
  auto num = [&](const char *l, const char *id, int &v, int lo, int hi) { row(l); ImGui::PushID(id); if (ImGui::InputInt("##n", &v, 0)) v = std::clamp(v, lo, hi); ImGui::PopID(); };
  if (g_sel.size() == 1 && *g_sel.begin() >= 0 && *g_sel.begin() < (int)g_p.parts.size()) {
    int i = *g_sel.begin(); auto &p = g_p.parts[i];
    if (!part) ImGui::SeparatorText(p.type == P_BUTTON ? (p.name + " button").c_str() : p.t().title);
    if (table("part")) {
      if (!p.t().single) {
        row("Name"); char b[24]; snprintf(b, sizeof b, "%s", p.name.c_str()); if (ImGui::InputText("##name", b, sizeof b)) p.name = b;
      }
      if (p.type == P_BUTTON && !g_phone) {
        row("Keyboard"); if (ImGui::Button(g_bind == p.uid ? "Press a key" : p.key.empty() ? "None" : p.key.c_str(), {-1, 0})) g_bind = p.uid;
      }
      for (size_t s = 0; s < p.pin.size(); s++) { row(p.t().sig.size() == 1 ? "Pin" : p.t().sig[s].name); pinCombo({i, (int)s}); }
      if (isLcd(p.type) || isOled(p.type)) { row("Type"); if (ImGui::BeginCombo("##ty", p.t().title)) { int to = -1; for (int t = 0; t < P_TYPES; t++) if (sameKind(t, p.type) && ImGui::Selectable(PART[t].title, t == p.type)) to = t; ImGui::EndCombo(); if (to >= 0) swapScreen(p, to); } }
      if (isLcd(p.type)) { num("Width", "w", p.v["width"], 16, 240); num("Height", "h", p.v["height"], 16, 320); num("X offset", "xo", p.v["xoff"], 0, 239); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Where the glass starts in the controller's memory"); num("Y offset", "yo", p.v["yoff"], 0, 319); }
      if (isOled(p.type)) { row("I2C address"); int a = p.v["oled_addr"] == 0x3D; if (ImGui::Combo("##ad", &a, "0x3C (usual)\0000x3D\0")) p.v["oled_addr"] = a ? 0x3D : 0x3C; row("Colour"); ImGui::Combo("##col", &p.v["color"], "White\000Blue\000Yellow and blue\0"); }
      if (p.type == P_LED) { row("Colour"); ImGui::Combo("##lc", &p.v["color"], "Red\0Green\0Yellow\0Blue\0White\0Orange\0"); }
      if (p.type == P_RES) {
        static const int val[] = {47, 100, 150, 220, 330, 470, 1000, 2200, 4700, 10000, 47000, 100000, 1000000};
        row("Value"); if (ImGui::BeginCombo("##ov", ohms(p.v["ohm"]).c_str(), ImGuiComboFlags_HeightLargest)) { for (int o : val) if (ImGui::Selectable(ohms(o).c_str(), o == p.v["ohm"])) p.v["ohm"] = o; ImGui::EndCombo(); }
        num("Other, in ohms", "oh", p.v["ohm"], 1, 10000000);
        Ref t = targetOf(p); row("Connected to"); if (ImGui::BeginCombo("##ot", t.ok() ? title(t).c_str() : "Nothing", ImGuiComboFlags_HeightLarge)) { if (ImGui::Selectable("Nothing", !t.ok())) attach(i, {}, 0); for (auto r : refs()) { ImGui::PushID(r.part * 16 + r.sig); if (ImGui::Selectable(title(r).c_str(), r == t)) attach(i, r, p.v["job"]); ImGui::PopID(); } ImGui::EndCombo(); }
        int job = p.v["job"]; row("Wired as"); if (ImGui::Combo("##oj", &job, "In line\0Pull-up to 3.3 V\0Pull-down to ground\0")) attach(i, targetOf(p), job);
      }
      if (p.type == P_POT) { row("Position"); float v = p.v["level"] / 10.f; if (ImGui::SliderFloat("##pl", &v, 0, 100, "%.0f%%")) p.v["level"] = (int)(v * 10 + .5f); }
      if (p.type == P_STRIP) { num("LEDs", "ct", p.v["count"], 1, 256); row("Shape"); ImGui::Combo("##sh", &p.v["shape"], "Strip\0Ring\0Panel, 8 wide\0"); row("Colour order"); ImGui::Combo("##od", &p.v["order"], "GRB (usual)\0RGB\0"); }
      if (p.type == P_BAT) { row("Charge"); ImGui::SliderInt("##bl", &p.v["level"], 0, 100, "%d%%"); }
      if (p.v.count("turn")) { row("Picture"); if (ImGui::Button("Turn a quarter", {-1, 0})) p.v["turn"] = (p.v["turn"] + 1) & 3; }
      ImGui::EndTable();
    }
    if (isLcd(p.type)) { check("Swap red and blue", p.v["bgr"]); check("Swap light and dark (non-IPS panel)", p.v["invert"]); check("Backlight is on when its pin is low", p.v["bl_active_low"]); }
    if (p.type == P_SD) { check("Card inserted", p.v["card"]); ImGui::SameLine(); if (ImGui::Button("Open sdcard folder")) openFolder(g_sdDir); ImGui::TextWrapped("Files are copied to the card at power on and reset. Files the firmware writes appear in the folder about a second later."); }
    if (p.type == P_BAT) { check("USB plugged in, charging", p.v["charging"]); ImGui::TextWrapped("BAT is the cell voltage halved by two resistors: %s now. In code: analogReadMilliVolts(BAT_ADC) * 2. CHG is low while charging.", volts(cellMv(p) / 2000.f).c_str()); }
    if (p.type == P_IRRX) { if (ImGui::Button("Remote control")) { if (g_emu.running) g_remote = true; else say("Power on first."); } ImGui::SameLine(); }
    if (p.type == P_BUZZER) check("Active buzzer (beeps by itself when on)", p.v["active"]);
    if (ImGui::Button("Rotate")) rotateSelected();
    ImGui::SameLine(); if (!p.t().single) { if (ImGui::Button("Duplicate")) duplicateSelected(); ImGui::SameLine(); }
    if (ImGui::Button("Delete")) removeSelected();
    if (part && g_sel.empty()) { ImGui::EndChild(); return; }
  } else if (!part) {
    ImGui::SeparatorText("Parts");
    if (g_p.parts.empty()) ImGui::TextUnformatted(g_phone ? "None yet. Add some on the bench." : "None yet. Use Add part above the bench.");
    else ImGui::TextUnformatted(g_phone ? "Tap a part on the bench to change it." : "Click a part to change its settings.");
    for (size_t i = 0; i < g_p.parts.size(); i++) { auto &p = g_p.parts[i]; std::string pins; for (int g : p.pin) pins += (pins.empty() ? "" : ", ") + (g < 0 ? std::string("-") : g < 49 ? pinName(g) : pinAt(g)); ImGui::PushID((int)i); if (ImGui::Selectable(nameOf(p).c_str(), g_sel.count((int)i))) { g_sel = {(int)i}; if (g_phone) g_toBench = true; } ImGui::SameLine(g_phone ? 150 : 190); if (p.type == P_RES) ImGui::TextDisabled("%s%s", ohms(p.v["ohm"]).c_str(), targetOf(p).ok() ? (", " + title(targetOf(p))).c_str() : ""); else ImGui::TextDisabled("%s%s", !p.pin.empty() && p.pin[0] >= 49 ? "" : "GPIO ", pins.c_str()); ImGui::PopID(); }
  }
  if (!part) {
  ImGui::SeparatorText("Board");
  ImGui::SetNextItemWidth(-1);
  if (ImGui::BeginCombo("##board", g_p.b().title, ImGuiComboFlags_HeightLargest)) { for (int c = 0; c < CHIPS; c++) { if (c) ImGui::Separator(); for (size_t i = 0; i < BOARD.size(); i++) if (BOARD[i].chip == c && ImGui::Selectable(BOARD[i].title, (int)i == g_p.board)) setBoard((int)i); } ImGui::EndCombo(); }
  if (g_p.b().chip == S3) { int ps = !g_p.v["psram_mb"] ? 0 : g_p.v["psram_octal"] ? 2 : 1; if (ImGui::Combo("PSRAM", &ps, "None\0002 MB quad (R2)\0008 MB octal (R8)\0")) { g_p.v["psram_mb"] = ps == 0 ? 0 : ps == 1 ? 2 : 8; g_p.v["psram_octal"] = ps == 2; } }
  if (g_p.b().chip == ESP32) { int ps = g_p.v["psram_mb"] ? 1 : 0; if (ImGui::Combo("PSRAM", &ps, "None (WROOM)\0004 MB (WROVER, TinyPICO)\0")) { g_p.v["psram_mb"] = ps ? 4 : 0; g_p.v["psram_octal"] = 0; } }
  if (int c = g_p.b().chip; c == S3 || c == C3 || c == ESP32) {
    ImGui::SeparatorText("Wi-Fi"); std::string w, a; { std::lock_guard<std::mutex> l(g_emu.m); w = g_emu.wifi; a = g_emu.ap; }
    ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(!g_emu.running ? "The network your code asks for is always there, with any name and password." : !w.empty() ? ("Joined \"" + w + "\".").c_str() : a.empty() ? "Not connected." : ("The chip's own network is \"" + a + "\".").c_str());
    ImGui::PopTextWrapPos();
    if (g_emu.running && !w.empty() && g_emu.webPort) { if (ImGui::Button("Open the chip's web page")) openWeb(g_emu.webPort); ImGui::SameLine(); ImGui::TextDisabled("localhost:%d", g_emu.webPort); }
    if (g_emu.running && !a.empty() && g_emu.apPort) { if (ImGui::Button("Open the page on its own network")) openWeb(g_emu.apPort); ImGui::SameLine(); ImGui::TextDisabled("localhost:%d", g_emu.apPort); }
    if (check("Firmware can reach the internet", g_p.v["internet"]) && g_emu.running) say("Press Reset or restart for this to take effect.");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Also your home network and this computer. Switch it off for firmware you don't trust.");
  }
  if (ImGui::Button("Erase saved data")) { powerOff(true); std::error_code ec; fs::remove(g_dir / "flash.bin", ec); fs::remove(g_dir / "flash.id", ec); if (!g_bin.empty()) powerOn(); else say("Saved data erased."); }
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Clears everything the firmware stored in flash, such as Preferences");
  ImGui::SeparatorText("App");
  ImGui::SliderInt("Volume", &g_p.v["volume"], 0, 100, "%d%%");
  if (!g_phone) check("Restart when the .bin is rebuilt", g_p.v["auto_reload"]);
  check("Logo on saved pictures", g_p.v["stamp"]);
  ImGui::SeparatorText("D\xc4\x83nutz DIY");
  if (ImGui::Button("Website")) SDL_OpenURL(SITE); ImGui::SameLine();
  if (ImGui::Button("Get firmware")) SDL_OpenURL((std::string(SITE) + "/firmware").c_str()); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Danutz Tools: community firmware to try on your build");
  ImGui::SameLine(); if (ImGui::Button("Community")) SDL_OpenURL((std::string(SITE) + "/community").c_str());
  }
  if (whole != pack(g_p) && g_undo.size() == undos) { if (shape() != before && !editing) { g_undo.push_back(whole); g_redo.clear(); editing = true; } changed(); }
  if (!ImGui::IsAnyItemActive()) editing = false;
  ImGui::EndChild();
}

// --------------------------------------------------------------- projects

struct Entry { fs::path dir; std::string name; int chip, board; };
static std::vector<Entry> g_list; static int g_cur = -1, g_want = -1;
static fs::path root() { return g_home / "projects"; }
static void scan() {
  g_list.clear(); std::error_code ec; std::vector<std::pair<int, fs::path>> d;
  for (auto &e : fs::directory_iterator(root(), ec)) { int n = atoi(U(e.path().filename()).c_str()); if (n > 0 && fs::exists(e.path() / "project.ini", ec)) d.push_back({n, e.path()}); }
  std::sort(d.begin(), d.end());
  for (auto &[n, p] : d) { Bytes b; Project q; if (readFile(p / "project.ini", b) && unpack(std::string(b.begin(), b.end()), q)) g_list.push_back({p, q.name, q.b().chip, q.board}); }
}
static fs::path newDir() { std::error_code ec; int n = 1; for (auto &e : fs::directory_iterator(root(), ec)) n = std::max(n, atoi(U(e.path().filename()).c_str()) + 1); fs::path d = root() / std::to_string(n); fs::create_directories(d, ec); return d; }
static int store(const Project &p) { fs::path d = newDir(); std::string s = pack(p); writeFile(d / "project.ini", Bytes(s.begin(), s.end())); scan(); for (size_t i = 0; i < g_list.size(); i++) if (g_list[i].dir == d) return (int)i; return 0; }
static void openProject(int i) {
  if (i < 0 || i >= (int)g_list.size()) return;
  powerOff(true); if (g_cur >= 0) saveProject();
  Bytes b; Project q; readFile(g_list[i].dir / "project.ini", b); unpack(std::string(b.begin(), b.end()), q); bool old = q.old; migrate(q);
  g_p = q; g_dir = g_list[i].dir; g_cur = i; g_undo.clear(); g_redo.clear(); g_sel.clear(); g_drag = {}; g_routes = {}; g_routeKey.clear(); g_bind = -1; g_boot = false; g_freeze = false; g_dirty = false; fitView(); if (old) saveProject();
  { std::lock_guard<std::mutex> l(g_emu.m); for (auto &f : g_emu.frame) { f.px.clear(); f.w = f.h = 0; f.no++; } g_emu.uart.clear(); g_emu.usb.clear(); g_emu.notes.clear(); g_emu.nowUs = 0; for (auto &e : g_emu.edges) e.clear(); for (auto &p : g_emu.pins) p = PinState(); }
  std::error_code ec; { fs::path b = g_p.bin.empty() ? fs::path() : P(g_p.bin).is_relative() ? g_dir / P(g_p.bin) : P(g_p.bin); g_bin = !b.empty() && fs::is_regular_file(b, ec) ? b : fs::path(); }
  std::string id = U(g_dir.filename()); writeFile(root() / "open.txt", Bytes(id.begin(), id.end()));
  say(g_bin.empty() ? std::string(g_phone ? "Open a firmware .bin for the " : "Open or drop in a firmware .bin for the ") + g_p.chip().name + "." : "Ready: " + U(g_bin.filename()) + ". Press Power on.");
}
static void openParts() {                                    // the project that parts_demo is wired for
  for (size_t i = 0; i < g_list.size(); i++) if (g_list[i].name == "Parts demo" && g_list[i].chip == S3) { openProject((int)i); return; }
  openProject(store(starter(boardOf(S3), 2)));
}
static void openFor(int chip, bool demo, bool mini) {
  if (mini) { for (size_t i = 0; i < g_list.size(); i++) if (g_list[i].board == miniOf(chip)) { openProject((int)i); return; } openProject(store(starter(miniOf(chip), 1))); return; }
  for (int pass = 0; pass < 2; pass++) for (size_t i = 0; i < g_list.size(); i++) if (g_list[i].chip == chip && (g_list[i].board == boardOf(chip) || (pass && !demo)) && (pass || !demo || g_list[i].name.find("demo") != std::string::npos)) { openProject((int)i); return; }
  openProject(store(starter(boardOf(chip), 1)));
}
static void removeProject(int i) {
  std::error_code ec; bool cur = i == g_cur; if (cur) { powerOff(true); g_cur = -1; g_dir.clear(); } fs::path d = g_list[i].dir, open = g_dir; fs::remove_all(d, ec); scan();
  if (g_list.empty()) store(starter(0, 1));
  if (cur) openProject(std::min(i, (int)g_list.size() - 1)); else for (size_t k = 0; k < g_list.size(); k++) if (g_list[k].dir == open) g_cur = (int)k;
}

// Settings from versions with two fixed builds
static void import(const fs::path &old, int chip) {
  Bytes b; if (!readFile(old / "board.ini", b)) return;
  std::map<std::string, std::string> v; std::istringstream in(std::string(b.begin(), b.end())); std::string l;
  while (std::getline(in, l)) { if (!l.empty() && l.back() == '\r') l.pop_back(); auto e = l.find('='); if (e != std::string::npos && l[0] != '#') v[l.substr(0, e)] = l.substr(e + 1); }
  Project p = starter(boardOf(chip), 1); p.bin = v["last_bin"];
  auto geti = [&](const std::string &k, int &x) { if (v.count(k)) x = atoi(v[k].c_str()); };
  for (auto &q : p.parts) {
    if (q.type == P_BUTTON) { auto &s = v["button_" + q.name]; auto c = s.find(','); if (!s.empty()) q.pin[0] = atoi(s.c_str()); if (c != std::string::npos) q.key = s.substr(c + 1); continue; }
    for (size_t s = 0; s < q.pin.size(); s++) geti(q.t().sig[s].prop, q.pin[s]);
    for (auto &[k, x] : q.v) geti(k, x);
    if (q.type == P_LCD) { geti("swap_red_blue", q.v["bgr"]); geti("rotate", q.v["turn"]); } if (q.type == P_OLED) { geti("oled_color", q.v["color"]); geti("rotate", q.v["turn"]); } if (q.type == P_SD) geti("sd_inserted", q.v["card"]); if (q.type == P_BUZZER) geti("active_buzzer", q.v["active"]);
  }
  for (auto &[k, x] : p.v) geti(k, x);
  int i = store(p); std::error_code ec; for (auto f : {"flash.bin", "flash.id"}) fs::copy_file(old / f, g_list[i].dir / f, ec);
}
static void firstRun() {
  std::error_code ec; fs::create_directories(root(), ec); scan(); if (!g_list.empty()) return;
  import(g_home / "data", S3); import(g_home / "data-c3", C3);
  auto has = [](int c) { for (auto &e : g_list) if (e.chip == c) return true; return false; };
  if (!has(S3)) store(starter(boardOf(S3), 1));
  if (!has(C3)) store(starter(boardOf(C3), 1));
}

static bool g_newOpen = false; static int g_rename = -1, g_delete = -1;
static void projectWindows() {
  static int board = 0, kind = 1; static char name[60] = "";
  if (g_newOpen) { g_newOpen = false; board = g_p.board; name[0] = 0; ImGui::OpenPopup("New project"); }
  ImVec2 c = ImGui::GetMainViewport()->GetCenter(); ImGui::SetNextWindowPos(c, ImGuiCond_Appearing, {.5f, .5f});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {22, 18});
  const float K = g_phone ? .7f : 1, S = ImGui::GetIO().DisplaySize.x - 16; if (g_phone) ImGui::SetNextWindowSize({std::min(S, 520.f), std::min(ImGui::GetIO().DisplaySize.y - 60, 620.f)});
  if (ImGui::BeginPopupModal("New project", nullptr, (g_phone ? ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove : ImGuiWindowFlags_AlwaysAutoResize) | ImGuiWindowFlags_NoSavedSettings)) {
    const float inner = ImGui::GetContentRegionAvail().x;
    for (int row = 0; row < 2; row++) {                          // full-size boards, then the thumb-sized ones at a larger scale
      ImGui::TextUnformatted(row ? "Super Mini and other tiny boards" : "Dev boards"); bool first = true;
      float bh = (row ? 172 : 204) * K + (g_phone ? 12 : 0), k = (row ? 3.7f : 2.2f) * K, used = 0;
      for (size_t i = 0; i < BOARD.size(); i++) {
        auto &b = BOARD[i]; if ((b.mini || b.chip == C3) != !!row) continue;
        if (!first && (!g_phone || used + 134 * K < inner)) ImGui::SameLine(); else used = 0; first = false; used += 134 * K + ImGui::GetStyle().ItemSpacing.x;
        if (A_BOARD.size() <= i) for (auto &x : BOARD) A_BOARD.push_back({x.art, x.ax, x.ay, x.aw, x.ah, {}, false});
        Art &a = A_BOARD[i]; if (!a.tried) loadArt(a);
        ImGui::PushID((int)i); ImVec2 p = ImGui::GetCursorScreenPos(), z = {134 * K, bh}; if (ImGui::InvisibleButton("b", z)) board = (int)i; bool h = ImGui::IsItemHovered();
        ImDrawList *d = ImGui::GetWindowDrawList(); d->AddRectFilled(p, {p.x + z.x, p.y + z.y}, IM_COL32(236, 238, 240, 255), 8); if (board == (int)i || h) d->AddRect(p, {p.x + z.x, p.y + z.y}, board == (int)i ? KEY_DN : IM_COL32(150, 154, 161, 255), 8, 0, board == (int)i ? 3 : 1.5f);
        SDL_Texture *t = nullptr; for (auto &m : a.mip) if (!t || m.first >= a.w * k) t = m.second;
        float cy = p.y + (bh - 28) / 2 + 3; if (t) d->AddImage((ImTextureID)(intptr_t)t, {p.x + z.x / 2 - a.w * k / 2, cy - a.h * k / 2}, {p.x + z.x / 2 + a.w * k / 2, cy + a.h * k / 2});
        const char *n = b.chip == ESP32 && b.mini ? "TinyPICO" : CHIP[b.chip].name; ImVec2 m = ImGui::CalcTextSize(n); d->AddText({p.x + z.x / 2 - m.x / 2, p.y + bh - 26}, IM_COL32(38, 40, 44, 255), n);
        if (h && !g_phone) ImGui::SetTooltip("%s", b.title);
        ImGui::PopID();
      }
    }
    ImGui::Spacing(); ImGui::RadioButton("With parts wired up", &kind, 1); if (!g_phone) ImGui::SameLine(); ImGui::RadioButton("Just the board", &kind, 0);
    static const char *what[CHIPS] = {"1.47\" screen, 10 buttons, microSD and a buzzer", "0.96\" OLED, 3 buttons and a buzzer", nullptr, nullptr, nullptr, nullptr}; auto w = what[BOARD[board].mini ? C3 : BOARD[board].chip];
    if (!g_phone) ImGui::SameLine(); if (!g_phone) ImGui::TextDisabled("%s", kind ? w ? w : "Screen, OLED, microSD, buttons and a buzzer, as the demo uses them" : "Add parts yourself");
    ImGui::SetNextItemWidth(g_phone ? inner - 60 : 360); ImGui::InputTextWithHint("Name", starter(board, 0).name.c_str(), name, sizeof name);
    ImGui::Spacing(); ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(110, 80, 245, 255));
    if (ImGui::Button("Create project")) { Project p = starter(board, kind); if (name[0]) p.name = name; g_want = store(p); ImGui::CloseCurrentPopup(); }
    ImGui::PopStyleColor(); ImGui::SameLine(); if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }
  static char rn[60]; static int who = -1;
  if (g_rename >= 0) { who = g_rename; g_rename = -1; snprintf(rn, sizeof rn, "%s", g_list[who].name.c_str()); ImGui::OpenPopup("Rename project"); }
  if (g_delete >= 0) { who = g_delete; g_delete = -1; ImGui::OpenPopup("Delete project"); }
  ImGui::SetNextWindowPos(c, ImGuiCond_Appearing, {.5f, .5f});
  if (ImGui::BeginPopupModal("Rename project", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::SetNextItemWidth(g_phone ? 260 : 320); if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere(); bool go = ImGui::InputText("##rn", rn, sizeof rn, ImGuiInputTextFlags_EnterReturnsTrue);
    if ((ImGui::Button("Rename") || go) && rn[0] && who < (int)g_list.size()) { if (who == g_cur) { g_p.name = rn; saveProject(); } else { Bytes b; Project q; readFile(g_list[who].dir / "project.ini", b); unpack(std::string(b.begin(), b.end()), q); q.name = rn; std::string s = pack(q); writeFile(g_list[who].dir / "project.ini", Bytes(s.begin(), s.end())); } g_list[who].name = rn; ImGui::CloseCurrentPopup(); }
    ImGui::SameLine(); if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }
  ImGui::SetNextWindowPos(c, ImGuiCond_Appearing, {.5f, .5f});
  if (ImGui::BeginPopupModal("Delete project", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
    if (g_phone) ImGui::PushTextWrapPos(280); else ImGui::PushTextWrapPos(-1); ImGui::Text("Delete \"%s\"? Its schematic and saved data can't be brought back.", who < (int)g_list.size() ? g_list[who].name.c_str() : ""); ImGui::TextUnformatted(g_phone ? "The sdcard folder stays." : "Your .bin and the sdcard folder stay."); ImGui::PopTextWrapPos();
    if (ImGui::Button("Delete project")) { if (who < (int)g_list.size()) removeProject(who); ImGui::CloseCurrentPopup(); }
    ImGui::SameLine(); if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }
  ImGui::PopStyleVar();
}
// Danutz DIY
static Art A_MARK{"../mark", 0, 0, 1, 1}, A_LOGO{"../logo", 0, 0, 1, 1}, A_STAMP{"../stamp", 0, 0, 1, 1};
static ImTextureID texOf(Art &a, float px) { if (!a.tried) loadArt(a); if (a.mip.empty()) return 0; auto *t = &a.mip[0]; for (auto &m : a.mip) if (m.first >= px) t = &m; return (ImTextureID)t->second; }
static void brand(ImFont *big, bool words) {
  float h = ImGui::GetFrameHeight(), k = 34; ImVec2 p = ImGui::GetCursorScreenPos(); const char *n = "D\xc4\x83nutz DIY"; ImVec2 z = words ? big->CalcTextSizeA(19, 1e9f, 0, n) : ImVec2(-8, 0);
  if (ImGui::InvisibleButton("brand", {k + 8 + z.x, h})) SDL_OpenURL(SITE);
  bool hov = ImGui::IsItemHovered(); if (hov) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); ImGui::SetTooltip("Open danutz-diy.com"); }
  auto d = ImGui::GetWindowDrawList(); float y = p.y + h / 2; if (auto t = texOf(A_MARK, k * ImGui::GetIO().DisplayFramebufferScale.x)) d->AddImage(t, {p.x, y - k / 2}, {p.x + k, y + k / 2});
  if (words) d->AddText(big, 19, {p.x + k + 8, y - z.y / 2}, hov ? IM_COL32(201, 190, 255, 255) : IM_COL32(242, 243, 250, 255), n);
  ImGui::SameLine(0, 18);
}
static void stars(ImVec2 a, ImVec2 b) {                          // the site's pixel stars, in the empty end of the top row
  static const float S[][3] = {{.12f, .30f, 1}, {.30f, .75f, 0}, {.47f, .2f, 0}, {.66f, .62f, 2}, {.84f, .25f, 0}, {.95f, .7f, 1}}; auto d = ImGui::GetWindowDrawList();
  if (b.x - a.x > 90) for (auto &s : S) { float x = floorf(a.x + s[0] * (b.x - a.x)), y = floorf(a.y + s[1] * (b.y - a.y)); ImU32 c = s[2] == 2 ? KEY_DN : s[2] ? IM_COL32(242, 243, 250, 255) : IM_COL32(201, 190, 255, 150);
    if (s[2]) { d->AddRectFilled({x - 4, y}, {x + 6, y + 2}, c); d->AddRectFilled({x, y - 4}, {x + 2, y + 6}, c); } else d->AddRectFilled({x, y}, {x + 2, y + 2}, c); }
}
static void projectTabs(float width) {
  static float used = 1e9f; ImVec2 at0 = ImGui::GetCursorScreenPos(); float room = width - ImGui::CalcTextSize("+ New project").x - 30;   // the button stays in view when the tabs don't fit
  ImGui::BeginChild("projects", {std::min(used, room), ImGui::GetFrameHeight() + 10}, 0, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollbar);
  if (ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel) ImGui::SetScrollX(ImGui::GetScrollX() - ImGui::GetIO().MouseWheel * 60);
  static int shown = -1;
  for (int i = 0; i < (int)g_list.size(); i++) {
    bool cur = g_cur == i; ImGui::PushID(i);
    ImGui::PushStyleColor(ImGuiCol_Button, cur ? KEY_DN : IM_COL32(18, 25, 64, 255)); ImGui::PushStyleColor(ImGuiCol_Text, cur ? IM_COL32(255, 255, 255, 255) : IM_COL32(214, 218, 240, 255)); ImGui::PushStyleColor(ImGuiCol_ButtonHovered, cur ? KEY_DN : IM_COL32(29, 38, 96, 255));
    if (ImGui::Button(((cur ? g_p.name : g_list[i].name) + "###p").c_str()) && !cur) g_want = i;
    ImGui::PopStyleColor(3);
    if (cur && shown != i) { ImGui::SetScrollHereX(.5f); shown = i; }
    if (ImGui::IsItemHovered() && !cur) ImGui::SetTooltip("%s", BOARD[g_list[i].board].title);
    if (ImGui::BeginPopupContextItem("pm")) {
      if (ImGui::MenuItem("Rename")) g_rename = i;
      if (ImGui::MenuItem("Duplicate")) { if (cur) saveProject(); Bytes b; Project q; readFile(g_list[i].dir / "project.ini", b); unpack(std::string(b.begin(), b.end()), q); q.name += " copy"; g_want = store(q); }
      if (ImGui::MenuItem("Delete")) g_delete = i;
      ImGui::EndPopup();
    }
    ImGui::PopID(); ImGui::SameLine(0, 4);
  }
  used = std::max(20.f, ImGui::GetCursorPosX());
  ImGui::EndChild();
  ImGui::SameLine(0, used > room ? 6 : 0); if (ImGui::Button("+ New project")) g_newOpen = true;
  stars({ImGui::GetItemRectMax().x + 20, at0.y}, {at0.x + width, at0.y + ImGui::GetFrameHeight()});
}

#ifndef ESP_IOS                                                 // stand-ins, to try the phone version on a PC
void platSafe(SDL_Window *, float o[4]) { auto z = ImGui::GetIO().DisplaySize; bool w = z.x > z.y; o[0] = o[2] = w ? 44 : 0; o[1] = w ? 0 : 44; o[3] = w ? 21 : 34; }
void platHaptic() {}
void platWeb(const std::string &u) { SDL_OpenURL(u.c_str()); }
void platShare(const std::string &) {}
void platLog() {}
void platPick() {}
std::string platPicked() { return {}; }
#endif
static void openDemo() {                                         // the one that comes with the app, for this project's chip
  static const char *f[CHIPS] = {"s3/handheld_test", "c3/c3_oled_demo", "esp32/any_demo", "c6/any_demo", "h2/any_demo", "c5/any_demo"};
  if (g_p.b().mini) { static const char *m[CHIPS] = {"mini/s3", "", "mini/tinypico", "mini/c6", "mini/h2", "mini/c5"}; if (m[g_p.b().chip][0]) { openBin(g_base / "demo" / m[g_p.b().chip] / "mini_demo.ino.bin"); return; } }
  openBin(g_base / "demo" / (std::string(f[g_p.b().chip]) + ".ino.bin"));
}
#include "phone.h"

// Draw the schematic into a picture file
static bool savePicture(const fs::path &file, ImFont *font) {
  Box b = drawn(); const float m = 5; bool logo = g_p.v["stamp"] && texOf(A_STAMP, 1e6f); float w = b.x1 - b.x0 + 2 * m, h = b.y1 - b.y0 + 2 * m + (logo ? 8 : 0); SDL_RendererInfo ri; int lim = 4096; const int most = g_phone ? 4096 : 8192;
  if (!SDL_GetRendererInfo(g_ren, &ri) && ri.max_texture_width > 0) lim = std::min(most, std::min(ri.max_texture_width, ri.max_texture_height));
  float s = std::min(24.f, lim / std::max(w, h)); int W = (int)(w * s), H = (int)(h * s);
  SDL_Texture *t = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, W, H); if (!t) return false;
  ImDrawList dl(ImGui::GetDrawListSharedData()); dl._ResetForNewFrame(); dl.PushTextureID(ImGui::GetIO().Fonts->TexID); dl.PushClipRect({0, 0}, {(float)W, (float)H});
  dl.AddRectFilled({0, 0}, {(float)W, (float)H}, PAPERY); drawScene(&dl, {(m - b.x0) * s, (m - b.y0) * s}, s, font, {}, true, {-1e6f, 0}, 1);
  if (logo) { int tw, th; SDL_QueryTexture(A_STAMP.mip[0].second, nullptr, nullptr, &tw, &th); float y = 7 * s, x = y * tw / th; dl.AddImage(texOf(A_STAMP, x), {W - 3 * s - x, H - 3 * s - y}, {W - 3 * s, H - 3 * s}); }
  dl.PopClipRect(); dl.PopTextureID();
  ImDrawData dd; dd.Valid = true; dd.CmdLists.push_back(&dl); dd.CmdListsCount = 1; dd.TotalVtxCount = dl.VtxBuffer.Size; dd.TotalIdxCount = dl.IdxBuffer.Size; dd.DisplayPos = {0, 0}; dd.DisplaySize = {(float)W, (float)H}; dd.FramebufferScale = {1, 1};
  SDL_SetRenderTarget(g_ren, t); SDL_RenderSetScale(g_ren, 1, 1); SDL_SetRenderDrawColor(g_ren, 236, 238, 240, 255); SDL_RenderClear(g_ren); ImGui_ImplSDLRenderer2_RenderDrawData(&dd, g_ren);
  std::vector<uint8_t> px((size_t)W * H * 4); bool ok = !SDL_RenderReadPixels(g_ren, nullptr, SDL_PIXELFORMAT_RGBA32, px.data(), W * 4);
  SDL_SetRenderTarget(g_ren, nullptr); SDL_DestroyTexture(t); if (!ok) return false;
  std::vector<uint8_t> rgb((size_t)W * H * 3); for (size_t i = 0; i < (size_t)W * H; i++) memcpy(&rgb[i * 3], &px[i * 4], 3);
  Bytes out; stbi_write_png_compression_level = 6;
  ok = stbi_write_png_to_func([](void *c, void *d, int n) { auto &o = *(Bytes *)c; o.insert(o.end(), (uint8_t *)d, (uint8_t *)d + n); }, &out, W, H, 3, rgb.data(), W * 3);
  return ok && writeFile(file, out);
}

static std::atomic<bool> g_back{false};                          // in the background, where drawing isn't allowed
static int backWatch(void *, SDL_Event *e) { if (e->type == SDL_APP_WILLENTERBACKGROUND || e->type == SDL_APP_DIDENTERBACKGROUND) g_back = true; if (e->type == SDL_APP_DIDENTERFOREGROUND) g_back = false; return 1; }

int main(int argc, char **argv) {
#ifdef ESP_IOS
  platLog(); SDL_SetHint(SDL_HINT_ORIENTATIONS, "Portrait LandscapeLeft LandscapeRight"); SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2"); SDL_SetHint(SDL_HINT_AUDIO_CATEGORY, "playback");
#endif
  SDL_SetHint(SDL_HINT_WINDOWS_DPI_SCALING, "1");
  SDL_SetHint(SDL_HINT_IME_SHOW_UI, "1");
  SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
  if (getenv("ESP_ENGINE")) SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "1");   // the mouse is a finger when trying the phone version
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) { SDL_Quit(); if (SDL_Init(SDL_INIT_VIDEO)) { SDL_ShowSimpleMessageBox(16, TITLE, SDL_GetError(), nullptr); return 1; } }
  { char *b = SDL_GetBasePath(); g_base = P(b ? b : "."); SDL_free(b); }
  std::error_code ec;
  // Portable by default; falls back to the user profile if this folder is read-only
  g_home = g_base; fs::create_directories(root(), ec);
  g_sdDir = g_base / "sdcard";
#ifdef ESP_IOS                                                  // the app's folder in the Files app
  g_phone = true; g_home = fs::path(getenv("HOME")) / "Documents"; g_sdDir = g_home / "sdcard"; fs::create_directories(root(), ec);
  SDL_AddEventWatch(backWatch, nullptr);
#endif
  if (!writeFile(root() / "check.tmp", {1})) { char *p = SDL_GetPrefPath("", "Esp32Sandbox"); g_home = P(p);
    fs::path old = fs::path(g_home).parent_path().parent_path() / "S3HandheldEmulator";   // the app's earlier name
    if (fs::exists(old / "data", ec) && !fs::exists(g_home / "data", ec)) for (auto &e : fs::directory_iterator(old, ec)) fs::rename(e.path(), g_home / e.path().filename(), ec);
    fs::create_directories(root(), ec); g_sdDir = g_home / "sdcard"; SDL_free(p); }
  fs::remove(root() / "check.tmp", ec); fs::create_directories(g_sdDir, ec);
  firstRun();
  { Bytes b; int i = 0; if (readFile(root() / "open.txt", b)) for (size_t k = 0; k < g_list.size(); k++) if (U(g_list[k].dir.filename()) == std::string(b.begin(), b.end())) i = (int)k; openProject(i); }

  // Developer options: --shot out.bmp seconds, --press NAME, --tab N, --serial TEXT
  int sizeW = 1540, sizeH = 880, cycle = 0;
#ifdef ESP_IOS
  g_phone = true;
#endif
  std::string shot, arg, picture; float shotAt = 0; int tab = -1; std::vector<std::string> press;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--shot" && i + 2 < argc) { shot = argv[++i]; shotAt = (float)atof(argv[++i]); }
    else if (a == "--press" && i + 1 < argc) press.push_back(argv[++i]);
    else if (a == "--chip" && i + 1 < argc) openProject(store(starter(boardOf(atoi(argv[++i])), 1)));
    else if (a == "--board" && i + 1 < argc) openProject(store(starter(atoi(argv[++i]), 1)));
    else if (a == "--switch" && i + 1 < argc) setBoard(atoi(argv[++i]));
    else if (a == "--project" && i + 1 < argc) openProject(atoi(argv[++i]));
    else if (a == "--view" && i + 1 < argc) g_p.v["view"] = atoi(argv[++i]);
    else if (a == "--tidy") tidyUp();
    else if (a == "--picture" && i + 1 < argc) picture = argv[++i];
    else if (a == "--shuffle" && i + 1 < argc) {               // put parts and wires in random places, to test the router
      srand(atoi(argv[++i])); for (auto &p : g_p.parts) { p.rot = rand() & 3; for (int n = 0; n < 500; n++) { p.x = snap(rand() % 190 - 20); p.y = snap(rand() % 130 - 25); bool ok = !body(p).hits(bodyB(), 5); for (auto &q : g_p.parts) if (&q != &p) ok &= !body(p).hits(body(q), 4); if (ok) break; } } }
    else if (a == "--phone") g_phone = true;
    else if (a == "--cycle" && i + 1 < argc) cycle = atoi(argv[++i]);   // run all demos one after the other, for so many rounds
    else if (a == "--page" && i + 1 < argc) g_page = atoi(argv[++i]);
    else if (a == "--finger" && i + 2 < argc) { ImVec2 q = {(float)atof(argv[i + 1]), (float)atof(argv[i + 2])}; g_fing[1000 + i] = {q, q, 0, 0}; i += 2; }
    else if (a == "--size" && i + 2 < argc) { sizeW = atoi(argv[++i]); sizeH = atoi(argv[++i]); }
    else if (a == "--tab" && i + 1 < argc) tab = atoi(argv[++i]);
    else arg = a;
  }

  SDL_Window *win = SDL_CreateWindow(TITLE, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, sizeW, sizeH, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
  if (!g_phone) SDL_SetWindowMinimumSize(win, 960, 560);
  { SDL_Rect u; if (!g_phone && !SDL_GetDisplayUsableBounds(0, &u) && (u.w < 1560 || u.h < 920)) SDL_MaximizeWindow(win); }
  SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_ACCELERATED);
  if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
  if (!ren) { SDL_ShowSimpleMessageBox(16, TITLE, SDL_GetError(), win); return 1; }
  SDL_AudioSpec as{}, got; as.freq = 48000; as.format = AUDIO_F32SYS; as.channels = 1; as.samples = 512; as.callback = audioCb;
  SDL_AudioDeviceID aud = SDL_OpenAudioDevice(nullptr, 0, &as, &got, 0);
  if (aud) SDL_PauseAudioDevice(aud, 0);

  g_ren = ren;
  { Bytes b; int w, h, n; if (readFile(g_base / "assets" / "logo.png", b)) if (stbi_uc *p = stbi_load_from_memory(b.data(), (int)b.size(), &w, &h, &n, 4)) { if (SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom(p, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32)) { SDL_SetWindowIcon(win, s); SDL_FreeSurface(s); } stbi_image_free(p); } }
  ImGui::CreateContext();
  auto &io = ImGui::GetIO(); io.IniFilename = nullptr;
  int ww, wh, rw, rh; SDL_GetWindowSize(win, &ww, &wh); SDL_GetRendererOutputSize(ren, &rw, &rh);
  float dpi = std::max(1.f, (float)rw / ww);
  static const ImWchar glyphs[] = {0x20, 0xff, 0x102, 0x103, 0x218, 0x21b, 0x3a9, 0x3a9, 0};   // the ohm sign as well
  auto font = [&](const char *f, float px) { Bytes b; ImFont *r = nullptr; if (readFile(g_base / "assets" / f, b)) { void *mem = IM_ALLOC(b.size()); memcpy(mem, b.data(), b.size()); r = io.Fonts->AddFontFromMemoryTTF(mem, (int)b.size(), px * dpi, nullptr, glyphs); if (r) r->Scale = 1 / dpi; } return r ? r : io.Fonts->AddFontDefault(); };
  ImFont *ui = font("Inter-Medium.otf", 16), *big = font("Inter-SemiBold.otf", 22), *mono = font("DejaVuSansMono.ttf", 14);
  ImGui_ImplSDL2_InitForSDLRenderer(win, ren); ImGui_ImplSDLRenderer2_Init(ren);
  auto &st = ImGui::GetStyle();
  st.WindowPadding = {16, 14}; st.FramePadding = {10, 6}; st.ItemSpacing = {8, 8}; st.FrameRounding = 8; st.ChildRounding = 6; st.PopupRounding = 6; st.WindowBorderSize = 0; st.FrameBorderSize = 1; st.ScrollbarSize = 12; st.TabRounding = 6; st.CellPadding = {5, 3};
  auto col = [&](int i, ImU32 c) { st.Colors[i] = ImGui::ColorConvertU32ToFloat4(c); };
  for (int i : {ImGuiCol_TitleBg, ImGuiCol_TitleBgActive, ImGuiCol_TitleBgCollapsed}) col(i, IM_COL32(10, 14, 39, 255));
  col(ImGuiCol_ModalWindowDimBg, IM_COL32(10, 11, 13, 130)); col(ImGuiCol_Header, IM_COL32(29, 38, 96, 255)); col(ImGuiCol_HeaderHovered, IM_COL32(29, 38, 96, 255)); col(ImGuiCol_HeaderActive, IM_COL32(42, 53, 126, 255)); col(ImGuiCol_FrameBgActive, IM_COL32(18, 25, 64, 255));
  st.WindowRounding = 8;
  col(ImGuiCol_WindowBg, IM_COL32(10, 14, 39, 255)); col(ImGuiCol_Text, IM_COL32(242, 243, 250, 255)); col(ImGuiCol_PopupBg, IM_COL32(12, 17, 48, 250));
  col(ImGuiCol_FrameBg, IM_COL32(12, 17, 48, 255)); col(ImGuiCol_FrameBgHovered, IM_COL32(18, 25, 64, 255)); col(ImGuiCol_FrameBgActive, IM_COL32(18, 25, 64, 255));
  col(ImGuiCol_Button, IM_COL32(29, 38, 96, 255)); col(ImGuiCol_ButtonHovered, IM_COL32(42, 53, 126, 255)); col(ImGuiCol_ButtonActive, IM_COL32(23, 32, 80, 255));
  col(ImGuiCol_Tab, IM_COL32(10, 14, 39, 255)); col(ImGuiCol_TabHovered, IM_COL32(29, 38, 96, 255)); col(ImGuiCol_TabSelected, IM_COL32(29, 38, 96, 255)); col(ImGuiCol_TabSelectedOverline, KEY_DN);
  col(ImGuiCol_ScrollbarBg, IM_COL32(7, 10, 30, 160)); col(ImGuiCol_ScrollbarGrab, IM_COL32(52, 64, 145, 255)); col(ImGuiCol_ScrollbarGrabHovered, IM_COL32(68, 82, 175, 255)); col(ImGuiCol_ScrollbarGrabActive, KEY_DN); col(ImGuiCol_TextDisabled, IM_COL32(140, 148, 190, 255)); col(ImGuiCol_Border, IM_COL32(45, 56, 122, 255)); col(ImGuiCol_CheckMark, KEY_DN); col(ImGuiCol_SliderGrab, KEY_DN); col(ImGuiCol_SliderGrabActive, KEY_DN); col(ImGuiCol_Separator, IM_COL32(40, 50, 110, 255)); col(ImGuiCol_TableHeaderBg, IM_COL32(10, 14, 39, 255));

  if (g_phone) { st.WindowPadding = {14, 14}; st.FramePadding = {11, 10}; st.ItemSpacing = {8, 9}; st.ScrollbarSize = 5; st.TouchExtraPadding = {3, 3}; st.FrameRounding = 10; st.PopupRounding = 14; st.ChildRounding = 12; st.WindowRounding = 14; st.GrabMinSize = 26; io.ConfigDragClickToInputText = false; }
  if (!arg.empty()) openBin(P(arg));

  std::string cu, cb, cn; size_t lu = 1, lb = 1, ln = 1; bool unread = false; size_t notesSeen = 0;
  Uint32 t0 = SDL_GetTicks(), lastCheck = 0; bool quit = false; fs::file_time_type pend{}; int stable = 0;
  char line[256] = ""; 
  while (!quit) {
    if (g_back) { SDL_PumpEvents(); SDL_Delay(30); continue; }
    SDL_Event e;
    g_ctrlKey = 0;
    while (SDL_PollEvent(&e)) {
      ImGui_ImplSDL2_ProcessEvent(&e);
      if (e.type == SDL_KEYDOWN && (e.key.keysym.mod & KMOD_CTRL)) { g_ctrlKey = e.key.keysym.sym; g_ctrlShift = e.key.keysym.mod & KMOD_SHIFT; }
      if (e.type == SDL_QUIT) quit = true;
      if (g_phone && (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERMOTION || e.type == SDL_FINGERUP)) phoneEvent(e);
      if (e.type == SDL_APP_WILLENTERBACKGROUND) saveProject();   // the system may end it from here on
      if (e.type == SDL_DROPFILE) { openBin(P(e.drop.file)); SDL_free(e.drop.file); }
      if (e.type == SDL_KEYDOWN && g_bind >= 0) {
        for (auto &p : g_p.parts) if (p.uid == g_bind && e.key.keysym.sym != SDLK_ESCAPE) { p.key = SDL_GetKeyName(e.key.keysym.sym); saveProject(); }
        g_bind = -1; continue;
      }
      if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) && !e.key.repeat) {
        bool dn = e.type == SDL_KEYDOWN && !io.WantTextInput && !io.KeyCtrl;
        for (auto &p : g_p.parts) if (p.type == P_BUTTON && p.key == SDL_GetKeyName(e.key.keysym.sym)) p.keyb = dn;
      }
      if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) for (auto &p : g_p.parts) p.keyb = false;
    }
    if (g_want >= 0) { int w = g_want; g_want = -1; openProject(w); }
    if (g_wantReset) { g_wantReset = false; powerOn(); }
    // Emulator ended by itself?
    if (g_emu.died()) {
      Bytes b; readFile(g_dir / "emulator.log", b); powerOff(true);
      say("The emulator stopped unexpectedly. " + std::string(b.begin(), b.begin() + std::min<size_t>(b.size(), 300)), true);
    }
    // Rebuilt firmware: wait until the file stops changing, then restart
    if (SDL_GetTicks() - lastCheck > 500) {
      lastCheck = SDL_GetTicks();
      if (g_p.v["auto_reload"] && g_emu.running && !g_bin.empty()) {
        auto t = fs::last_write_time(g_bin, ec);
        if (!ec && t != g_binTime) { if (t == pend) stable++; else { pend = t; stable = 0; } if (stable >= 2) { stable = 0; powerOn(); if (!g_msgBad) say("The .bin was rebuilt, so it was restarted."); } }
      }
    }
    // SD card: bring files over once the firmware has stopped writing for a moment
    {
      static uint8_t seenW = 0; static Uint32 quietSince = 0, lastLook = 0; static bool pending = false; uint8_t wr;
      { std::lock_guard<std::mutex> l(g_emu.m); wr = g_emu.sdWrites; }
      Uint32 now = SDL_GetTicks();
      if (!g_sdRunning || !g_emu.running) { seenW = 0; pending = false; lastLook = now; }
      else {
        if (wr != seenW) { seenW = wr; pending = true; quietSince = now; }
        if (pending && now - quietSince > 1000) {
          pending = false; std::string er; int n = sdSyncBack(g_dir / "sd.img", g_sdDir, er, true);
          if (n) { g_sdStamp = folderStamp(g_sdDir); say(std::to_string(n) + (n == 1 ? " file" : " files") + " written by the firmware saved to the sdcard folder."); }
        } else if (!pending && now - lastLook > 3000) {
          lastLook = now; uint64_t h = folderStamp(g_sdDir);
          if (h != g_sdStamp) { g_sdStamp = h; say("The sdcard folder changed. Press Reset to load it onto the card."); }
        }
      }
    }
    if (cycle > 0) {
      static const char *f[] = {"s3/handheld_test", "c3/c3_oled_demo", "esp32/any_demo", "c6/any_demo", "h2/any_demo", "c5/any_demo", "parts/parts_demo", "mini/tinypico/mini_demo"}; static int k = 0; static Uint32 next = 0; static uint64_t f0 = 0;
      if (SDL_GetTicks() > next) {
        if (k) { std::lock_guard<std::mutex> l(g_emu.m); uint64_t n = g_emu.frame[0].no + g_emu.frame[1].no; std::string u = g_emu.uart.size() > g_emu.usb.size() ? g_emu.uart : g_emu.usb; size_t q = u.rfind("fps"); fprintf(stderr, "CYCLE %d %s: %s, %d frames, %s\n", k, f[(k - 1) % 8], g_emu.running ? "running" : "NOT RUNNING", (int)(n - f0), q == std::string::npos ? "-" : u.substr(q, u.find_first_of("\r\n", q) - q).c_str()); }
        if (k == cycle * 8) { fprintf(stderr, "CYCLE done\n"); cycle = 0; }
        else { openBin(g_base / "demo" / (std::string(f[k % 8]) + ".ino.bin")); next = SDL_GetTicks() + 9000; k++; std::lock_guard<std::mutex> l(g_emu.m); f0 = g_emu.frame[0].no + g_emu.frame[1].no; }
      }
    }
    updateScreens();
    { std::lock_guard<std::mutex> l(g_emu.m);
      Part *z = find(P_BUZZER); bool act = z && z->v["active"];
      float f = act ? (g_emu.buzLevel || (g_emu.running && z->pin[0] >= 49 && railG(z->pin[0]) >= 0 && z->pin[0] != GND_) ? 2400.f : 0) : (float)g_emu.buzFreq;
      a_freq = f > 20000 || !z ? 0 : f; a_vol = g_p.v["volume"] / 100.f; }
    { a_mix = g_p.v["volume"] / 50.f; static uint32_t c = 0; static Uint32 t = 0; if (g_emu.pcmLoud != c) { c = g_emu.pcmLoud; t = SDL_GetTicks(); } std::lock_guard<std::mutex> k(g_emu.pm); g_pcmNow = g_emu.running && c && SDL_GetTicks() - t < 250 ? g_emu.pcmRate : 0; }

    if (g_phone) {
      static bool typing = false; if (io.WantTextInput != typing) { typing = io.WantTextInput; if (typing) SDL_StartTextInput(); else SDL_StopTextInput(); }   // the on-screen keyboard
      if (auto f = platPicked(); !f.empty()) openBin(P(f));
    }
    ImGui_ImplSDLRenderer2_NewFrame(); ImGui_ImplSDL2_NewFrame(); if (g_phone) io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen); if (g_phone && g_lift && g_fing.empty() && !--g_lift) io.AddMousePosEvent(-FLT_MAX, -FLT_MAX); ImGui::NewFrame();
    ImGui::PushFont(ui);
    ImGui::SetNextWindowPos({0, 0}); ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("main", nullptr, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    size_t nn; { std::lock_guard<std::mutex> l(g_emu.m); nn = g_emu.notes.size(); }
    if (nn > notesSeen) {
      std::string nw, bad, l1; { std::lock_guard<std::mutex> l(g_emu.m); nw = g_emu.notes.substr(std::min(notesSeen, g_emu.notes.size())); }
      std::istringstream in(nw); bool joined = false;
      while (std::getline(in, l1)) if (l1.rfind("Wi-Fi: joined", 0) == 0) joined = true; else if (l1.rfind("Wi-Fi: wrong", 0) == 0 || l1.rfind("Wi-Fi:", 0) != 0) bad += l1 + "\n";
      if (!bad.empty()) {
        unread = true;
        say(bad.find("SD card:") != std::string::npos ? "The SD card can't work with this firmware's setup. The Wiring tab explains the fix." : "The firmware has a problem worth a look. See the Wiring tab.", true);
      } else if (joined) say("Wi-Fi is up. If the firmware has a web page, click the antenna to open it.");
    }
    notesSeen = nn;
    bool on = g_emu.running;
    auto serial = [&] {
        static int port = 0; size_t un, bn;
        { std::lock_guard<std::mutex> l(g_emu.m); // Both ports carry the boot messages; what counts is what the sketch prints after them
          auto own = [](const std::string &s) { size_t k = s.rfind("entry 0x"); if (k != std::string::npos) k = s.find('\n', k); return k == std::string::npos ? (size_t)0 : s.size() - k - 1; };
          un = own(g_emu.uart); bn = own(g_emu.usb); }
        // Sketches built with "USB CDC On Boot" print to USB: follow whichever port has more to say
        static bool manual = false; if (!on) manual = false;
        if (!manual) port = bn > un ? 1 : 0;
        if (ImGui::RadioButton("UART0", port == 0)) { port = 0; manual = true; } ImGui::SameLine();
        if (ImGui::RadioButton("USB", port == 1)) { port = 1; manual = true; } ImGui::SameLine();
        if (ImGui::SmallButton("Copy")) ImGui::SetClipboardText((port ? cb : cu).c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton("Clear")) { std::lock_guard<std::mutex> l(g_emu.m); (port ? g_emu.usb : g_emu.uart).clear(); }
        float h = -(ImGui::GetFrameHeightWithSpacing());
        if (port) logView("usb", g_emu.usb, cb, lb, h, mono); else logView("uart", g_emu.uart, cu, lu, h, mono);
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##send", "Type and press Enter to send", line, sizeof line, ImGuiInputTextFlags_EnterReturnsTrue)) { g_emu.sendSerial(std::string(line) + "\n", port); line[0] = 0; ImGui::SetKeyboardFocusHere(-1); }
    };
    if (g_phone) { phoneFrame(win, ui, big, mono, serial, cn, ln, unread); if (g_toBench) { g_toBench = false; g_page = 1; } }
    else {
    float panel = std::clamp(io.DisplaySize.x * 0.31f, 340.f, 460.f);
    ImVec2 full = ImGui::GetContentRegionAvail();

    ImGui::BeginChild("left", {full.x - panel - 16, 0}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    brand(big, ImGui::GetContentRegionAvail().x > 720); projectTabs(ImGui::GetContentRegionAvail().x);
    { ImVec2 a = ImGui::GetCursorScreenPos(), z = ImGui::CalcTextSize("Open .bin"); ImGui::GetWindowDrawList()->AddRectFilled({a.x + 2, a.y + 3}, {a.x + z.x + 22, a.y + ImGui::GetFrameHeight() + 3}, KEY_DN, 8); }
    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(242, 243, 250, 255)); ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(255, 255, 255, 255)); ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(201, 190, 255, 255)); ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(10, 14, 39, 255));
    if (ImGui::Button("Open .bin")) pickBin(win);
    ImGui::PopStyleColor(4);
    ImGui::SameLine();
    if (ImGui::Button(on ? "Power off" : "Power on")) { if (on) powerOff(); else powerOn(); }
    ImGui::SameLine(); ImGui::BeginDisabled(!on);
    if (ImGui::Button("Reset")) powerOn();
    ImGui::EndDisabled(); ImGui::SameLine();
    auto gap = [] { ImVec2 p = ImGui::GetCursorScreenPos(); ImGui::GetWindowDrawList()->AddLine({p.x + 5, p.y + 5}, {p.x + 5, p.y + ImGui::GetFrameHeight() - 5}, IM_COL32(45, 56, 122, 255)); ImGui::Dummy({10, 1}); ImGui::SameLine(); };
    int &view = g_p.v["view"], &sigs = g_p.v["signals"];
    if (view) {
      gap();
      if (ImGui::Button("Add part")) ImGui::OpenPopup("addpart");
      ImGui::SetNextWindowPos({ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y + 4}, ImGuiCond_Appearing); if (ImGui::BeginPopup("addpart")) { if (addMenu({}, false)) ImGui::CloseCurrentPopup(); ImGui::EndPopup(); }
      ImGui::SameLine(); if (ImGui::Button("Tidy")) tidyUp(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Rearrange the parts around the board so fewer wires cross");
      ImGui::SameLine(); ImGui::BeginDisabled(g_undo.empty()); if (ImGui::Button("Undo")) { restore(g_undo, g_redo, "undo"); g_sel.clear(); } ImGui::EndDisabled();
      ImGui::SameLine(); if (ImGui::Button("Fit")) fitView(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Show everything (F)");
      ImGui::SameLine(); if (ImGui::GetContentRegionAvail().x < 305) ImGui::NewLine();   // small window: second row
      if (ImGui::Button("Save picture")) g_picture = true; if (ImGui::IsItemHovered()) ImGui::SetTooltip("Save the schematic as a PNG");
      ImGui::SameLine();
    }
    gap();
    if (ImGui::Button(view ? "Device view" : "Bench view")) { view ^= 1; for (auto &p : g_p.parts) p.mouse = false; saveProject(); }
    ImGui::SameLine(); if (ImGui::Button("Signals")) { sigs ^= 1; saveProject(); }
    if (g_dirty) {
      ImGui::SameLine(); if (ImGui::GetContentRegionAvail().x < 180) ImGui::NewLine();
      ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(110, 80, 245, 255)); if (ImGui::Button("Apply and restart")) powerOn(); ImGui::PopStyleColor();
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("The running firmware still sees the old wiring");
    }
    ImVec2 av = ImGui::GetContentRegionAvail(), org = ImGui::GetCursorScreenPos();
    float foot = ImGui::GetTextLineHeightWithSpacing() * 2 + 12;
    float sig = sigs ? std::clamp(av.y * 0.27f, 130.f, 260.f) : 0;
    ImVec2 area = {av.x, av.y - foot - (sig > 0 ? sig + 10 : 0)};
    if (view) drawBench(org, area, ui, big); else { updateRoutes(false); drawDevice(org, area, big, ui); }
    if (sig > 0) { ImGui::SetCursorScreenPos({org.x, org.y + area.y + 10}); drawSignals(sig, mono); }
    ImGui::SetCursorScreenPos({org.x, org.y + av.y - foot + 8});
    ImGui::PushTextWrapPos(0);
    if (!g_bin.empty()) { ImGui::TextUnformatted(U(g_bin.filename()).c_str()); }
    ImGui::PushStyleColor(ImGuiCol_Text, g_msgBad ? IM_COL32(255, 160, 122, 255) : IM_COL32(172, 179, 216, 255));
    ImGui::TextUnformatted(g_msg.c_str()); ImGui::PopStyleColor(); ImGui::PopTextWrapPos();
    ImGui::EndChild();

    ImGui::SameLine(0, 16);
    ImGui::BeginChild("right", {0, 0});
    if (ImGui::BeginTabBar("tabs")) {
      if (g_showSettings) { g_showSettings = false; tab = 3; }
      auto sel = [&](int i) { return tab == i ? ImGuiTabItemFlags_SetSelected : 0; };
      if (ImGui::BeginTabItem("Serial", nullptr, sel(0))) {
        serial();
        ImGui::EndTabItem();
      }
      if (ImGui::BeginTabItem("Pins", nullptr, sel(1))) { pinTable(); ImGui::EndTabItem(); }
      if (ImGui::BeginTabItem(unread ? "Wiring *###w" : "Wiring###w", nullptr, sel(2))) { unread = false; wiringTab(cn, ln, mono); ImGui::EndTabItem(); }
      if (ImGui::BeginTabItem("Settings", nullptr, sel(3))) { settings(); ImGui::EndTabItem(); }
      if (shot.empty()) tab = -1;
      ImGui::EndTabBar();
    }
    ImGui::EndChild();
    }
    projectWindows();
    ImGui::End();
    remoteWindow();
    ImGui::PopFont();

    float el = (SDL_GetTicks() - t0) / 1000.f;
    for (auto &n : press) for (auto &p : g_p.parts) if (p.name == n) p.latch = el > shotAt - 2;
    for (auto &p : g_p.parts) if (p.type == P_BUTTON) {
      int w = p.down() && p.pin[0] >= 0 && p.pin[0] < 49 ? p.pin[0] : -1;
      if (!g_emu.running) p.sent = -1; else if (w != p.sent) { int was = p.sent; p.sent = w; if (was >= 0) { bool still = false; for (auto &q : g_p.parts) still |= q.sent == was; if (!still) g_emu.pin(was, false); } if (w >= 0) g_emu.pin(w, true); }
    }
    if (g_emu.running) partsDrive();
    { bool low = false; for (auto &p : g_p.parts) low |= (p.type == P_BUTTON && p.pin[0] == RST_ && p.down()) || ((p.type == P_JOY || p.type == P_ENC) && p.pin[2] == RST_ && p.sw);   // the reset pin on ground stops the chip
      if (low && g_emu.running) { powerOff(true); g_held = true; say("Held in reset."); } else if (!low && g_held) { g_held = false; g_wantReset = true; } }
    ImGui::Render();
    SDL_RenderSetScale(ren, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
    SDL_SetRenderDrawColor(ren, 10, 14, 39, 255); SDL_RenderClear(ren);
    ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), ren);
    if (!shot.empty() && el > shotAt) {
      SDL_GetRendererOutputSize(ren, &rw, &rh);
      SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, rw, rh, 32, SDL_PIXELFORMAT_ARGB8888);
      SDL_RenderReadPixels(ren, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch); SDL_SaveBMP(s, shot.c_str()); quit = true;
    }
    SDL_RenderPresent(ren);
    if (!picture.empty() && el > shotAt - 1 && routesReady()) { printf("picture %d\n", savePicture(P(picture), big)); picture.clear(); }
    if (g_picture && (routesReady() || g_routes.seq == 0)) {
      g_picture = false; fs::path f = askPicture(g_p.name);
      if (!f.empty()) { if (savePicture(f, big)) { if (g_phone) platShare(U(f)); else say("Picture saved: " + U(f.filename()) + " in " + U(f.parent_path().filename()) + "."); } else say("Can't save the picture there.", true); }
      SDL_RaiseWindow(win);
    }
    if (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) SDL_Delay(50);
  }
  powerOff(true);
  saveProject();
  if (aud) SDL_CloseAudioDevice(aud);
  ImGui_ImplSDLRenderer2_Shutdown(); ImGui_ImplSDL2_Shutdown(); ImGui::DestroyContext();
  SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
  return 0;
}
