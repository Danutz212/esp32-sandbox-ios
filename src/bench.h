// The bench: the board and its parts, dragging and wiring, and the signal timeline.
// Included by main.cpp.

// ---------------------------------------------------------------- part art

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STB_IMAGE_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../third/stb/stb_image.h"
#pragma GCC diagnostic pop
// Drawn in millimetres; x, y, w, h is what the picture covers, measured from the part's own corner
struct Art { const char *file; float x, y, w, h; std::vector<std::pair<int, SDL_Texture *>> mip; bool tried = false; };
static Art A_LCD{"lcd", -.6f, -.6f, 45.2f, 26.6f}, A_SD{"sd", -.6f, -.6f, 21.2f, 19.2f}, A_CARD{"sdcard", -.2f, -.2f, 4.4f, 11.4f},
           A_RES{"res", -1.4f, -.2f, 6, 2.25f}, A_SOT{"sot", -1.1f, -1.6f, 3.7f, 3.2f}, A_OLED{"oled", -1.5f, -1.5f, 30.8f, 31.6f}, A_OLED13{"oled13", -1.5f, -1.5f, 38.4f, 36.5f},
           A_OLED91{"oled91", -1, -1, 40, 14}, A_LED{"led", -1, -8.6f, 12.2f, 13}, A_IRLED{"irled", -1, -8.6f, 12.2f, 13}, A_RESIST{"resistor", -1, -1, 14.7f, 4.6f}, A_POT{"pot", -1, -1, 19, 26.8f}, A_JOY{"joy", -1, -1, 36, 28.2f}, A_ENC{"enc", -1, -1, 28.2f, 20.6f}, A_IRRX{"irrx", -1, -1, 9.6f, 32}, A_BAT{"bat", -2.6f, -1, 86.6f, 36}, A_AMP{"amp", -1, -10, 52, 30.1f}, A_WS{"ws", -.1f, -.1f, 5.2f, 5.2f},
           A_TACT{"tact", -1.6f, -1.2f, 9.2f, 8.8f}, A_BUZ{"buzzer", -1.4f, -1.4f, 15.4f, 15.8f};
static std::vector<Art> A_BOARD;
#include "screens_art.inc"
static Art &artOf(int t) { auto i = A_SCREEN.find(PART[t].id); if (i != A_SCREEN.end()) return i->second; return t == P_BUTTON ? A_TACT : t == P_LCD ? A_LCD : t == P_OLED ? A_OLED : t == P_OLED13 ? A_OLED13 : t == P_OLED91 ? A_OLED91 : t == P_SD ? A_SD : t == P_LED ? A_LED : t == P_RES ? A_RESIST : t == P_IRTX ? A_IRLED : t == P_POT ? A_POT : t == P_JOY ? A_JOY : t == P_ENC ? A_ENC : t == P_IRRX ? A_IRRX : t == P_BAT ? A_BAT : t == P_AMP ? A_AMP : t == P_STRIP ? A_WS : A_BUZ; }
static void loadArt(Art &a) {                                    // with half-size copies, so it stays smooth when small
  a.tried = true; Bytes b; int w, h, n;
  if (!readFile(g_base / "assets" / "parts" / (std::string(a.file) + ".png"), b)) return;
  stbi_uc *p = stbi_load_from_memory(b.data(), (int)b.size(), &w, &h, &n, 4); if (!p) return;
  std::vector<uint8_t> v(p, p + w * h * 4); stbi_image_free(p);
  for (;;) {
    SDL_Texture *t = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h); if (!t) return;
    SDL_UpdateTexture(t, nullptr, v.data(), w * 4); SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
    a.mip.push_back({w, t}); if (std::min(w, h) < 24) return;
    int W = w / 2, H = h / 2; std::vector<uint8_t> o(W * H * 4);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
      int s[4] = {}; for (int k = 0; k < 4; k++) { const uint8_t *q = &v[((y * 2 + (k >> 1)) * w + x * 2 + (k & 1)) * 4]; for (int c = 0; c < 3; c++) s[c] += q[c] * q[3]; s[3] += q[3]; }
      for (int c = 0; c < 3; c++) o[(y * W + x) * 4 + c] = s[3] ? s[c] / s[3] : v[((y * 2) * w + x * 2) * 4 + c];
      o[(y * W + x) * 4 + 3] = s[3] / 4;
    }
    v.swap(o); w = W; h = H;
  }
}

// ------------------------------------------------------------------- bench

static int railOf(int kind) { return kind == K_GND ? 1 : kind == K_V5 ? 2 : kind == K_V33 ? 0 : -1; }   // power nets: 3.3 V, ground, 5 V
static int padRail(const Part &p, int pad) { int k = p.t().pad[pad].kind; if (k < 0 && p.tap.count(pad)) if (int h = tapOf((int)(&p - g_p.parts.data()), pad); h >= 0) return railG(headers()[h].gpio); return k == K_RB && p.v.at("job") && targetOf(p).ok() ? p.v.at("job") - 1 : railOf(k); }
static const char *RAIL[4] = {"3.3 V supply", "Ground", "5 V supply", "Battery supply"};

// The supply a pad's wire runs to, also when it's a signal that is tied to one
static int netRail(int part, int pad) {
  auto &p = g_p.parts[part]; if (int r = padRail(p, pad); r >= 0) return r;
  Ref t = padRef(part, pad); int k = p.t().pad[pad].kind; return !t.ok() || k == K_RB || (k >= 0 && inLine(t) >= 0) ? -1 : railG(pinOf(t));
}
struct Cam { float cx = 0, cy = 0, z = 0; } g_cam;               // centre in mm, pixels per mm; z 0: fit everything
static std::set<int> g_sel;                                      // selected parts; -1 is the board
static bool g_boot = false;
static RouteThread g_router; static RouteDone g_routes; static uint64_t g_posted = 0; static std::string g_routeKey;
enum { D_NONE, D_PRESS, D_TOUCH, D_KNOB, D_PAN, D_PARTS, D_WIRE, D_PIN, D_LEG, D_MARQUEE, D_BEND, D_TAP };   // D_TAP: a part's supply wire; ref is the part and the pad
//   // D_LEG: a leg of a resistor; ref is the resistor and which leg
static struct { int kind = D_NONE; Ref ref; int gpio = -1, hx = -1; ImVec2 from, last; bool moved = false, saved = false; std::vector<std::pair<int, ImVec2>> start; struct Give { int part, pad, idx; ImVec2 at; float share; }; std::vector<Give> give; int bend = -1; ImVec2 off{}; std::vector<ImVec2> was; } g_drag;   // give: bends that go along with a moving part, and how much
static std::vector<Wire> g_before;                               // the wires as they were when a drag began
static ImVec2 g_menuAt; static struct { int part = -1, pad = -1, bend = -1; } g_menuWire;
static std::vector<Wire> livePaths();


// Where a resistor's value is written in saved pictures: above it, or beside it when it stands
static ImVec2 valueAt(const Part &p) { Box b = body(p); return p.rot & 1 ? ImVec2(b.x1 + 3.6f, (b.y0 + b.y1) / 2) : ImVec2((b.x0 + b.x1) / 2, b.y0 - 1.3f); }
static Box bounds() { Box a = bodyB(); for (auto &p : g_p.parts) { Box b = body(p); a = {std::min(a.x0, b.x0), std::min(a.y0, b.y0), std::max(a.x1, b.x1), std::max(a.y1, b.y1)}; } return a; }
static Box drawn() { Box a = bounds(); for (auto &p : g_p.parts) if (p.type == P_RES) { ImVec2 c = valueAt(p); a = {std::min(a.x0, c.x - 4), std::min(a.y0, c.y - 1.5f), std::max(a.x1, c.x + 4), std::max(a.y1, c.y + 1.5f)}; } for (auto &q : livePaths()) for (auto &p : q.pts) a = {std::min(a.x0, p.x), std::min(a.y0, p.y), std::max(a.x1, p.x), std::max(a.y1, p.y)}; return a; }
static void fitView() { g_cam.z = 0; }

static Term termOf(const Part &p, const PadDef &d) { return {at(p, d.x, d.y), turnDir(d.dir, p.rot)}; }

static float tally(const RouteDone &d, bool show = false) {      // how untidy the wiring is: crossings count most, then kinks, corners, squeezed wires and length
  int turns = 0, kinks = 0, cross = 0; float close = 0, len = 0; struct S { ImVec2 a, b; int net; bool h; }; std::vector<S> v;
  for (auto &q : d.w) { turns += std::max(0, (int)q.pts.size() - 2); for (size_t i = 1; i < q.pts.size(); i++) { ImVec2 a = q.pts[i - 1], b = q.pts[i]; float l = fabsf(a.x - b.x) + fabsf(a.y - b.y); len += l; if (i > 1 && i + 1 < q.pts.size() && l < 1.4f) kinks++; v.push_back({{std::min(a.x, b.x), std::min(a.y, b.y)}, {std::max(a.x, b.x), std::max(a.y, b.y)}, q.net, fabsf(a.y - b.y) < .01f}); } }
  for (size_t i = 0; i < v.size(); i++) for (size_t j = 0; j < i; j++) { auto &p = v[i], &q = v[j]; if (p.net == q.net) continue; if (p.h != q.h) { auto &h = p.h ? p : q, &w = p.h ? q : p; cross += w.a.x > h.a.x + .05f && w.a.x < h.b.x - .05f && h.a.y > w.a.y + .05f && h.a.y < w.b.y - .05f; } else { float gap = p.h ? fabsf(p.a.y - q.a.y) : fabsf(p.a.x - q.a.x), o = p.h ? std::min(p.b.x, q.b.x) - std::max(p.a.x, q.a.x) : std::min(p.b.y, q.b.y) - std::max(p.a.y, q.a.y); if (gap < 1 && o > 0) close += o; } }
  if (show) fprintf(stderr, "tally: cross %d turns %d kinks %d close %.0f len %.0f\n", cross, turns, kinks, close, len);
  return cross * 6 + kinks * 10 + turns * 2.5f + close * .5f + len * .06f + d.lost * 200 + d.over * 20;
}
// The bench as the router sees it
static RouteJob describe() {
  RouteJob j;
  Box b = bodyB(); j.box.push_back({b.x0 - .5f, b.y0 - .5f, b.x1 + .5f, b.y1 + .5f});
  auto hp = headers();
  for (size_t i = 0; i < g_p.parts.size(); i++) {
    auto &p = g_p.parts[i]; Box z = body(p); float m = p.type == P_BUTTON ? .1f : .4f, u = p.type != P_BUTTON || p.rot & 1 ? m : .7f, v = p.type != P_BUTTON || !(p.rot & 1) ? m : .7f; j.box.push_back({z.x0 - u, z.y0 - v, z.x1 + u, z.y1 + v});   // a button's legs stick out
    // Room for the values in saved pictures
    if (p.type == P_RES) { ImVec2 c = valueAt(p); if (p.rot & 1) j.box.push_back({z.x1, c.y - 1.2f, c.x + 3.2f, c.y + 1.2f}); else j.box.push_back({c.x - 3.2f, c.y - 1.1f, c.x + 3.2f, z.y0}); }
    if (p.type == P_LCD) j.box.push_back(boxOf(at(p, 37, 25), at(p, 49.4f, 28)));
    for (size_t n = 0; n < p.t().pad.size(); n++) {
      auto &d = p.t().pad[n]; Wire w; w.a = termOf(p, d); w.part = (int)i; w.pad = (int)n; if (auto b = p.bend.find((int)n); b != p.bend.end()) w.via = b->second;
      if (d.kind == K_NC) continue;
      if (int r = netRail((int)i, (int)n); r >= 0) {
        if (int h = tapOf((int)i, (int)n); h >= 0) { w.net = 1000 + r; w.b = {hp[h].p, hp[h].dir}; w.hx = h; j.sig.push_back(w); } else j.pow[r].push_back(w);
        continue;
      }
      Ref t = padRef((int)i, (int)n); if (!t.ok() || d.kind == K_RB) continue;   // the wire between a resistor and its part starts at the part
      if (int r = d.kind >= 0 ? inLine(t) : -1; r >= 0) { w.net = 200 + r; w.to = r; w.b = termOf(g_p.parts[r], PART[P_RES].pad[1]); j.sig.push_back(w); continue; }
      int g = pinOf(t); for (size_t h = 0; h < hp.size() && g >= 0; h++) if (hp[h].gpio == g) { w.net = g + 1; w.b = {hp[h].p, hp[h].dir}; w.hx = (int)h; j.sig.push_back(w); break; }
    }
  }
  for (size_t h = 0; h < hp.size(); h++) { int s = railG(hp[h].gpio); if (s >= 0) { j.pin[s].push_back({hp[h].p, hp[h].dir}); j.hx[s].push_back((int)h); } }
  return j;
}
// Describe the bench to the router whenever something on it moved
static void updateRoutes(bool quick) {
  std::ostringstream k; k << g_p.board << ' ' << g_p.x << ' ' << g_p.y << ' ' << g_p.rot;
  for (auto &p : g_p.parts) { k << '|' << p.type << ' ' << p.x << ' ' << p.y << ' ' << p.rot; if (p.type == P_STRIP) k << ' ' << p.v.at("count") << ' ' << p.v.at("shape"); for (int g : p.pin) k << ' ' << g; for (auto &[n, h] : p.tap) k << 't' << n << ' ' << h; for (auto &[n, b] : p.bend) { k << '/' << n; for (auto &e : b) k << ' ' << e.x << ' ' << e.y; } if (p.type == P_RES) k << ' ' << targetOf(p).part << ' ' << p.onSig << ' ' << p.v.at("job"); }
  std::string key = k.str(); static bool wasQuick = false;
  if (key != g_routeKey || (wasQuick && !quick)) {
    g_routeKey = key; wasQuick = quick; RouteJob j = describe(); j.seq = ++g_posted; j.quick = quick;
    if (g_drag.kind == D_BEND && !g_routes.w.empty()) {   // while bending, only this wire is worked out again
      auto mine = [&](const Wire &q) { return q.part == g_drag.ref.part && q.pad == g_drag.ref.sig; };
      std::vector<Wire> m; for (auto &q : j.sig) if (mine(q)) m.push_back(q); j.sig = m; for (int n = 0; n < 4; n++) { m.clear(); for (auto &q : j.pow[n]) if (mine(q)) m.push_back(q); j.pow[n] = m; }
      for (auto &q : g_routes.w) if (!mine(q)) j.stay.push_back(q);
      j.only = j.quick = true;
    }
    g_router.post(std::move(j));
  }
  RouteDone d; if (g_router.take(d)) { if (getenv("ESP_ROUTE")) fprintf(stderr, "route: wires %zu lost %d overlaps %d %.1f ms%s\n", d.w.size(), d.lost, d.over, d.ms, d.quick ? " quick" : ""), tally(d, true); g_routes = std::move(d); }
}
static bool routesReady() { return g_routes.seq == g_posted && !g_routes.quick; }
// How far along a wire the point nearest to p is, 0 to 1
static float along(const Wire &q, ImVec2 p, ImVec2 *spot = nullptr) {
  float b = 1e9f, len = 0, at = 0;
  for (size_t i = 1; i < q.pts.size(); i++) { ImVec2 a = q.pts[i - 1], c = q.pts[i]; float l = hypotf(c.x - a.x, c.y - a.y), t = l > 0 ? std::clamp(((p.x - a.x) * (c.x - a.x) + (p.y - a.y) * (c.y - a.y)) / (l * l), 0.f, 1.f) : 0; ImVec2 e = {a.x + t * (c.x - a.x), a.y + t * (c.y - a.y)}; float d = hypotf(e.x - p.x, e.y - p.y); if (d < b) { b = d; at = len + t * l; if (spot) *spot = e; } len += l; }
  return len > 0 ? at / len : 0;
}
static std::vector<ImVec2> *bendsOf(int part, int pad) { if (part < 0 || part >= (int)g_p.parts.size()) return nullptr; auto &b = g_p.parts[part].bend; auto i = b.find(pad); return i == b.end() ? nullptr : &i->second; }
// Where the handles of its bends are drawn: on the wire, also when it had to go around something
static std::vector<ImVec2> handles(const Wire &q) { std::vector<ImVec2> r; if (auto b = bendsOf(q.part, q.pad)) for (auto &e : *b) { ImVec2 n = e; along(q, e, &n); r.push_back(n); } return r; }
// The last finished paths, with their ends moved to where the pads are now
static std::vector<Wire> livePaths() {
  auto w = g_routes.w; auto hp = headers();
  std::vector<Wire> r;
  for (auto &q : w) {
    if (q.part < 0 || q.part >= (int)g_p.parts.size() || q.pts.size() < 2) continue;
    auto &p = g_p.parts[q.part]; if (q.pad >= (int)p.t().pad.size()) continue;
    auto &d = p.t().pad[q.pad]; int rail = netRail(q.part, q.pad); Ref ref = padRef(q.part, q.pad); if (d.kind == K_NC || (rail >= 0) != (q.net >= 1000) || (rail >= 0 && rail != q.net - 1000)) continue;
    if (int h = rail >= 0 ? tapOf(q.part, q.pad) : -1; h >= 0 && h != q.hx) continue;
    if (rail < 0 && (!ref.ok() || (d.kind >= 0 ? inLine(ref) : -1) != q.to)) continue;
    if (rail < 0 && q.to < 0 && (q.hx < 0 || q.hx >= (int)hp.size() || hp[q.hx].gpio != pinOf(ref))) continue;
    auto stick = [&](ImVec2 to, bool first, int dir) { size_t n = q.pts.size(); auto &e = first ? q.pts[0] : q.pts[n - 1]; if (fabsf(e.x - to.x) + fabsf(e.y - to.y) < .01f) return; e = to; if (n > 2) { auto &m = first ? q.pts[1] : q.pts[n - 2]; (dir < 2 ? m.y : m.x) = dir < 2 ? to.y : to.x; } };
    Term a = termOf(p, d);
    stick(a.p, true, a.dir);
    if (q.to >= 0) { Term e = termOf(g_p.parts[q.to], PART[P_RES].pad[1]); stick(e.p, false, e.dir); }
    else if (!q.joined && q.hx >= 0 && q.hx < (int)hp.size()) stick(hp[q.hx].p, false, hp[q.hx].dir);
    r.push_back(q);
  }
  return r;
}
static float distTo(const Wire &q, ImVec2 p) { float b = 1e9f; for (size_t i = 1; i < q.pts.size(); i++) { ImVec2 a = q.pts[i - 1], c = q.pts[i]; float l = (c.x - a.x) * (c.x - a.x) + (c.y - a.y) * (c.y - a.y), t = l > 0 ? std::clamp(((p.x - a.x) * (c.x - a.x) + (p.y - a.y) * (c.y - a.y)) / l, 0.f, 1.f) : 0; b = std::min(b, hypotf(a.x + t * (c.x - a.x) - p.x, a.y + t * (c.y - a.y) - p.y)); } return b; }

// Whether a point is on a part's cap (buttons), or on the board's BOOT or RST
static ImVec2 localOf(const Part &p, ImVec2 m) { ImVec2 q = turn({m.x - p.x, m.y - p.y}, 4 - p.rot); return {q.x + p.t().px, q.y + p.t().py}; }
static bool onGlass(const Part &p, ImVec2 m, ImVec2 *uv = nullptr) {   // on the picture of a touch screen; uv: where, in the panel's own upright directions
  if (!isLcd(p.type) || !screenInfo(p.type).touch) return false;
  auto &s = screenInfo(p.type); ImVec2 q = localOf(p, m); float x = (q.x - s.cx) / s.w + .5f, y = (q.y - s.cy) / s.h + .5f;
  if (uv) { float X = std::clamp(x, 0.f, 1.f), Y = std::clamp(y, 0.f, 1.f); int k = p.v.at("turn") & 3; *uv = k == 0 ? ImVec2(X, Y) : k == 1 ? ImVec2(1 - Y, X) : k == 2 ? ImVec2(1 - X, 1 - Y) : ImVec2(Y, 1 - X); }
  return x >= 0 && x <= 1 && y >= 0 && y <= 1;
}
static bool onKnob(const Part &p, ImVec2 m) {                     // knobs, sticks and the like that the mouse can work
  ImVec2 q = localOf(p, m);
  switch (p.type) { case P_POT: return hypotf(q.x - 8.5f, q.y - 8.4f) < 7.5f; case P_JOY: return hypotf(q.x - 17.4f, q.y - 11.3f) < 11; case P_ENC: return hypotf(q.x - 9.8f, q.y - 7.9f) < 6; case P_IRRX: return q.y < 8; } return false;
}
static bool g_remote = false; static int g_pcmNow = 0;
static std::string volts(float v) { char b[24]; snprintf(b, sizeof b, "%.2f V", v); return b; }
static int cellMv(const Part &p) {                               // what a LiPo cell measures at a given charge
  static const int t[11] = {3300, 3600, 3700, 3740, 3770, 3800, 3850, 3920, 4000, 4080, 4200}; float x = std::clamp(p.v.at("level"), 0, 100) / 10.f; int i = std::min(9, (int)x);
  int mv = (int)(t[i] + (t[i + 1] - t[i]) * (x - i)); return p.v.at("charging") ? std::min(4200, mv + 60) : mv;
}
static bool onCap(const Part &p, ImVec2 m) { return p.type == P_BUTTON && hypotf(m.x - p.x, m.y - p.y) < 2.1f; }
static int partAt(ImVec2 m) {                                    // -2 nothing, -1 the board
  for (int i = (int)g_p.parts.size() - 1; i >= 0; i--) { Box b = body(g_p.parts[i]); if (m.x >= b.x0 && m.x <= b.x1 && m.y >= b.y0 && m.y <= b.y1) return i; }
  Box b = bodyB(); return m.x >= b.x0 && m.x <= b.x1 && m.y >= b.y0 && m.y <= b.y1 ? -1 : -2;
}

struct Look { Ref ref; int gpio = -1, power = -1; bool any() const { return ref.ok() || gpio >= 0 || power >= 0; } };   // what the cursor is on
struct Live { PinState ps[49]; uint32_t rate[2], pf[16]; int pd[16]; int bl[2]; bool run; };
static Live live() { Live l; l.run = g_emu.running; std::lock_guard<std::mutex> g(g_emu.m); std::copy(g_emu.pins, g_emu.pins + 49, l.ps); std::copy(g_emu.spiRate, g_emu.spiRate + 2, l.rate); std::copy(g_emu.pwmFreq, g_emu.pwmFreq + 16, l.pf); std::copy(g_emu.pwmDuty, g_emu.pwmDuty + 16, l.pd); l.bl[0] = litBy(g_emu.bright[0]); l.bl[1] = g_emu.bright[1]; return l; }
static bool busy(const Live &l, int g) {
  if (!l.run || g < 0 || g >= 49) return false;
  auto &p = l.ps[g]; bool a = l.rate[0] > 200, b = l.rate[1] > 200;
  return p.toggles > 1 || ((p.sig == 103 || p.sig == 101 || p.miso2 || p.sig == 301 || p.sig == 303) && a) || ((p.sig == 66 || p.sig == 68 || p.miso3) && b) || (p.sig >= 500 && p.sig < 516 && l.pf[p.sig - 500] && l.pd[p.sig - 500] > 0 && l.pd[p.sig - 500] < 255);
}

// How brightly something driven by a pin lights up, 0 to 1
static float pinBright(const Live &l, int g) {
  if ((l.run || g_held) && railG(g) >= 0) return g != GND_;                  // straight on a supply
  if (!l.run || g < 0 || g >= 49) return 0;
  auto &q = l.ps[g]; if (q.sig >= 500 && q.sig < 516 && l.pf[q.sig - 500]) return l.pd[q.sig - 500] / 255.f;
  return !q.outEn ? 0 : busy(l, g) ? .5f : q.level ? 1.f : 0.f;
}
static uint32_t stripRgb(const Part &p, int i) {
  if (p.pin[0] < 0 || p.pin[0] >= 49 || !g_emu.running) return 0;
  std::lock_guard<std::mutex> k(g_emu.m); auto &b = g_emu.strip[p.pin[0]]; if ((int)b.size() < 3 * i + 3) return 0;
  return p.v.at("order") ? b[3 * i] << 16 | b[3 * i + 1] << 8 | b[3 * i + 2] : b[3 * i + 1] << 16 | b[3 * i] << 8 | b[3 * i + 2];
}

static const ImU32 PAPERY = IM_COL32(236, 238, 240, 255), DARK = IM_COL32(18, 19, 22, 255);

// Everything on the bench. Used for the window and, larger, for saved pictures.
static void drawScene(ImDrawList *d, ImVec2 o, float s, ImFont *font, const Look &look, bool screenOnly, ImVec2 mouse, float pxScale) {
  auto to = [&](ImVec2 p) { return ImVec2(o.x + p.x * s, o.y + p.y * s); };
  auto l = live(); auto hp = headers(); auto &B = g_p.b();
  auto pic = [&](Art &a, const std::function<ImVec2(float, float)> &f, float x = 0, float y = 0) {
    if (!a.tried) loadArt(a);
    float px = a.w * s * pxScale; SDL_Texture *t = nullptr; for (auto &m : a.mip) if (!t || m.first >= px) t = m.second;
    ImVec2 q[4] = {to(f(x + a.x, y + a.y)), to(f(x + a.x + a.w, y + a.y)), to(f(x + a.x + a.w, y + a.y + a.h)), to(f(x + a.x, y + a.y + a.h))};
    if (t) d->AddImageQuad((ImTextureID)(intptr_t)t, q[0], q[1], q[2], q[3]); else d->AddQuadFilled(q[0], q[1], q[2], q[3], DARK);
  };
  auto text = [&](float mm, ImVec2 c, ImU32 col, const std::string &t) { float px = mm * s; if (px < 3) return; ImVec2 m = font->CalcTextSizeA(px, 1e9f, 0, t.c_str()); c = to(c); d->AddText(font, px, {c.x - m.x / 2, c.y - m.y / 2}, col, t.c_str()); };
  auto shine = [&](ImVec2 p, ImU32 c) { p = to(p); float al = (c >> 24) / 255.f;  d->AddCircleFilled(p, 1.5f * s, (c & 0xffffff) | (ImU32)(0x38 * al) << 24); d->AddCircleFilled(p, .8f * s, (c & 0xffffff) | (ImU32)(0x70 * al) << 24); d->AddRectFilled({p.x - .4f * s, p.y - .4f * s}, {p.x + .4f * s, p.y + .4f * s}, c, .1f * s); };

  // The board
  auto fb = [&](float x, float y) { return atB(x, y); };
  if (A_BOARD.empty()) for (auto &b : BOARD) A_BOARD.push_back({b.art, b.ax, b.ay, b.aw, b.ah, {}, false});
  pic(A_BOARD[g_p.board], fb);
  if ((l.run || g_held) && B.pwr.x > 0) shine(atB(B.pwr.x, B.pwr.y), IM_COL32(255, 70, 60, 255));
  if (l.run) for (auto &t : B.tips) {                            // RGB LED: strongest channel sets how bright it looks
    int g = 0; if (sscanf(t.t.c_str(), "RGB LED on GPIO %d", &g) != 1 || g < 0 || g >= 49) continue;
    uint32_t c; { std::lock_guard<std::mutex> k(g_emu.m); c = g_emu.rgb[g]; if (!c && B.chip == S3 && !B.mini) c = g_emu.rgb[38]; }
    if (B.chip == ESP32 && !(l.ps[13].outEn && !l.ps[13].level)) c = 0;   // TinyPICO: the LED has a power switch
    int r = c >> 16 & 255, gr = c >> 8 & 255, b = c & 255, m = std::max({r, gr, b}); if (!m) continue;
    shine(atB(t.x + t.w / 2, t.y + std::min(t.w, t.h) / 2), IM_COL32(r * 255 / m, gr * 255 / m, b * 255 / m, (int)(255 * std::pow(m / 255.f, .35f))));
  }
  if (l.run && B.ledPin >= 0) {                              // plain LED, as bright as its PWM signal makes it
    auto &q = l.ps[B.ledPin]; bool pwm = q.sig >= 500 && q.sig < 516 && l.pf[q.sig - 500];
    float v = pwm ? l.pd[q.sig - 500] / 255.f : busy(l, B.ledPin) ? .5f : q.level ? 1.f : 0.f;
    if (!B.ledHigh) v = 1 - v; else if (!q.outEn && !pwm && !busy(l, B.ledPin)) v = 0;
    bool blue = B.chip == C3 || B.chip == C6 || B.chip == H2;
    if (v > .01f) shine(atB(B.led.x, B.led.y), blue ? IM_COL32(70, 140, 255, (int)(255 * std::pow(v, .5f))) : IM_COL32(255, 70, 60, (int)(255 * std::pow(v, .5f))));
  }
  for (int k = 0; k < 2; k++) { ImVec2 c = k ? B.rst : B.boot, p = atB(c.x, c.y), h = g_p.rot & 1 ? ImVec2(B.cap.y, B.cap.x) : B.cap; bool in = fabsf(mouse.x - p.x) < 2 && fabsf(mouse.y - p.y) < 1.6f; if (in && l.run) { p = to(p); d->AddRectFilled({p.x - h.x * s, p.y - h.y * s}, {p.x + h.x * s, p.y + h.y * s}, g_drag.kind == D_PRESS && !g_drag.ref.ok() ? KEY_DN : IM_COL32(90, 92, 96, 255), std::min(h.x, h.y) * s); } }

  // The parts
  for (size_t i = 0; i < g_p.parts.size(); i++) {
    auto &p = g_p.parts[i]; auto f = [&](float x, float y) { return at(p, x, y); };
    auto screen = [&](int n, float cx, float cy, float gw, float gh, float round) {   // glass centre and size on the part
      auto &S = g_scr[n]; ImVec2 q[4]; float w = gw, h = gh;
      int sw = S.w, sh = S.h; if (sw && sh) { float k = std::min(gw / sw, gh / sh); w = sw * k; h = sh * k; }
      const float cxs[4] = {-1, 1, 1, -1}, cys[4] = {-1, -1, 1, 1}; for (int k = 0; k < 4; k++) q[k] = to(f(cx + cxs[k] * w / 2, cy + cys[k] * h / 2));
      int bl = l.bl[n];
      if (l.run && S.tex && bl > 0) {
        int g = (int)(255 * std::pow(bl / 255.f, 0.55f)); ImU32 c = IM_COL32(g, g, g, 255);
        if (p.rot == 0) d->AddImageRounded((ImTextureID)(intptr_t)S.tex, q[0], q[2], {0, 0}, {1, 1}, c, round * s); else d->AddImageQuad((ImTextureID)(intptr_t)S.tex, q[0], q[1], q[2], q[3], {0, 0}, {1, 0}, {1, 1}, {0, 1}, c);
      } else if (!screenOnly) text(1.35f, f(cx, cy), IM_COL32(150, 154, 161, 255), !l.run ? g_held ? "In reset" : "Powered off" : n ? "Not started" : "Backlight is off");
    };
    switch (p.type) {
    case P_BUTTON: {
      pic(A_TACT, f); ImVec2 c = to({p.x, p.y}); bool dn = p.down(), h = onCap(p, mouse) && l.run;
      if (dn) d->AddCircleFilled(c, 1.8f * s, KEY_DN); else if (h) d->AddCircleFilled(c, 1.8f * s, IM_COL32(84, 88, 95, 255));
      ImU32 gc = dn ? PAPER : IM_COL32(178, 181, 187, 255); static const char *ar[4] = {"UP", "DOWN", "LEFT", "RIGHT"}; int k = -1; for (int j = 0; j < 4; j++) if (p.name == ar[j]) k = j;
      if (k >= 0) arrow(d, c, k, .8f * s, gc); else { std::string n = p.name.substr(0, p.name.size() > 3 ? 3 : p.name.size()); if (n == "STA") n = "ST"; text(n.size() > 1 ? 1.15f : 2.1f, {p.x, p.y}, gc, n); }
      break; }
    case P_LCD: pic(A_LCD, f); pic(A_RES, f, 43.7f, 18.13f); pic(A_SOT, f, 43.5f, 21.59f); screen(0, 19.2f, 12.68f, 32.4f, 17.45f, 2); if (screenOnly) text(1.7f, f(43.2f, 26.8f), DARK, "LEDA: " + ohms(15)); break;
    case P_OLED: pic(A_OLED, f); screen(1, 13.65f, 12.3f, 21.74f, 10.87f, 0); break;
    case P_OLED13: pic(A_OLED13, f); screen(1, 17.7f, 14.35f, 29.42f, 14.7f, 0); break;
    case P_OLED91: pic(A_OLED91, f); screen(1, 18.59f, 5.99f, 22.38f, 5.58f, 0); break;
    default: if (isLcd(p.type)) { auto &q = screenInfo(p.type); pic(artOf(p.type), f); screen(0, q.cx, q.cy, q.w, q.h, 0); } break;
    case P_SD: if (p.v["card"]) pic(A_CARD, f, 19.4f, 3.5f); pic(A_SD, f); break;
    case P_LED: case P_IRTX: {
      pic(artOf(p.type), f); ImVec2 c = to(f(5.08f, -4.8f)); if (p.type == P_IRTX) { if (l.run && ImGui::GetTime() < p.hot) for (int k = 1; k <= 3; k++) d->AddCircle(c, (2.6f + k * .8f) * s, IM_COL32(176, 90, 220, 230 - k * 55), 0, .2f * s); break; }
      static const ImU32 k[] = {IM_COL32(255, 48, 40, 255), IM_COL32(40, 214, 84, 255), IM_COL32(255, 205, 40, 255), IM_COL32(52, 120, 255, 255), IM_COL32(255, 252, 240, 255), IM_COL32(255, 138, 30, 255)}; ImU32 col = k[p.v.at("color") % 6]; float v = std::pow(pinBright(l, p.pin[0]), .5f);
      if (int r = inLine({(int)i, 0}); r >= 0) v *= std::min(1.f, std::pow(220.f / g_p.parts[r].v.at("ohm"), .35f));   // more resistance, less light
      auto tint = [&](std::vector<ImVec2> q, ImU32 k) { for (auto &e : q) d->PathLineTo(to(f(e.x, e.y))); d->PathFillConvex(k); };   // coloured plastic: the dome and its rim
      std::vector<ImVec2> dome = {{2.58f, -.5f}}; for (int j = 0; j <= 16; j++) { float a = 3.14159f - j * 3.14159f / 16; dome.push_back({5.08f + 2.5f * cosf(a), -5.1f - 2.5f * sinf(a)}); } dome.push_back({7.58f, -.5f});
      ImU32 body = (col & 0xffffff) | (ImU32)(120 + 100 * v) << 24; tint(dome, body); tint({{2.18f, -.5f}, {7.63f, -.5f}, {7.63f, .45f}, {2.18f, .45f}}, body);
      if (v > .02f) { for (int r = 1; r <= 5; r++) d->AddCircleFilled(c, (2.4f + r * .9f) * s, (col & 0xffffff) | (ImU32)(34 * v) << 24); d->AddCircleFilled(to(f(5.08f, -4)), 1.35f * s, IM_COL32(255, 255, 255, (int)(170 * v))); }
      d->AddLine(to(f(3.3f, -1.4f)), to(f(3.3f, -5)), IM_COL32(255, 255, 255, 120), .35f * s); break; }
    case P_RES: {                                              // two digits, how many zeros, and gold for 5 %
      static const ImU32 k[] = {IM_COL32(28, 28, 28, 255), IM_COL32(107, 63, 34, 255), IM_COL32(179, 40, 45, 255), IM_COL32(222, 118, 40, 255), IM_COL32(226, 196, 58, 255), IM_COL32(62, 140, 74, 255), IM_COL32(52, 92, 170, 255), IM_COL32(124, 72, 156, 255), IM_COL32(128, 132, 138, 255), IM_COL32(240, 240, 236, 255)};
      const ImU32 gold = IM_COL32(201, 160, 68, 255); pic(A_RESIST, f); int m = p.v.at("ohm"), z = 0; while (m >= 100) { m = (m + 5) / 10; z++; } if (m < 10) { m *= 10; z = -1; }
      const ImU32 c[4] = {k[m / 10 % 10], k[m % 10], z < 0 ? gold : k[std::min(z, 9)], gold}; const float x[4] = {4.05f, 5.4f, 6.45f, 8.45f};
      for (int j = 0; j < 4; j++) { float h = j == 1 || j == 2 ? 1.05f : 1.25f; ImVec2 a = to(f(x[j] - .25f, 1.3f - h)), b = to(f(x[j] + .25f, 1.3f + h)); d->AddRectFilled({std::min(a.x, b.x), std::min(a.y, b.y)}, {std::max(a.x, b.x), std::max(a.y, b.y)}, c[j]); }
      if (screenOnly) text(2, valueAt(p), DARK, ohms(p.v.at("ohm")));
      break; }
    case P_POT: {                                              // knurled 6 mm shaft with its slot
      pic(A_POT, f); ImVec2 c = to(f(8.5f, 8.4f)); float a = (p.v.at("level") * .3f - 150) / 57.2958f + p.rot * 1.5708f; d->AddCircleFilled(c, 3 * s, IM_COL32(196, 202, 207, 255), 40); d->AddCircle(c, 3 * s, IM_COL32(112, 119, 126, 255), 40, .16f * s);
      for (int i = 0; i < 18; i++) { float b = a + i * .34907f; d->AddLine({c.x + sinf(b) * 2.45f * s, c.y - cosf(b) * 2.45f * s}, {c.x + sinf(b) * 2.95f * s, c.y - cosf(b) * 2.95f * s}, IM_COL32(120, 127, 134, 255), .2f * s); }
      d->AddCircleFilled(c, 2.3f * s, IM_COL32(218, 223, 227, 255), 36); d->AddLine({c.x - sinf(a) * 2.6f * s, c.y + cosf(a) * 2.6f * s}, {c.x + sinf(a) * 2.6f * s, c.y - cosf(a) * 2.6f * s}, IM_COL32(58, 63, 69, 255), .75f * s);
      break; }
    case P_JOY: {                                              // thumb cap: a wide skirt and the dished top that tilts
      pic(A_JOY, f); ImVec2 o0 = to(f(17.4f, 11.3f)), c = to(f(17.4f + p.jx * 2.4f, 11.3f + p.jy * 2.4f)); float r = p.sw ? 8.6f : 9;
      d->AddCircleFilled({o0.x + .3f * s, o0.y + .45f * s}, 11 * s, IM_COL32(0, 0, 0, 70), 64); d->AddCircleFilled(o0, 11 * s, IM_COL32(27, 29, 33, 255), 64); d->AddCircle(o0, 10.9f * s, IM_COL32(62, 66, 73, 255), 64, .2f * s);
      d->AddCircleFilled({c.x + .3f * s, c.y + .5f * s}, r * s, IM_COL32(0, 0, 0, 110), 56); d->AddCircleFilled(c, r * s, IM_COL32(43, 46, 52, 255), 56); d->AddCircle(c, (r - .2f) * s, IM_COL32(78, 83, 91, 255), 56, .25f * s);
      d->AddCircleFilled(c, (r - 1.5f) * s, p.sw ? KEY_DN : IM_COL32(33, 35, 40, 255), 52); d->AddCircle(c, (r - 1.5f) * s, IM_COL32(23, 25, 28, 255), 52, .25f * s); d->AddCircleFilled({c.x - 1.6f * s, c.y - 1.8f * s}, 2.6f * s, IM_COL32(255, 255, 255, 10), 32);
      break; }
    case P_ENC: {                                              // 6 mm D shaft
      pic(A_ENC, f); ImVec2 c = to(f(9.8f, 7.9f)); float a = p.turned * .314159f + p.rot * 1.5708f; d->AddCircleFilled(c, 3 * s, p.sw ? KEY_DN : IM_COL32(206, 211, 215, 255), 40); d->AddCircle(c, 3 * s, IM_COL32(108, 115, 122, 255), 40, .18f * s);
      for (int j = 0; j <= 12; j++) { float b = a - 1.05f + j * .175f; d->PathLineTo({c.x + sinf(b) * 2.92f * s, c.y - cosf(b) * 2.92f * s}); } d->PathFillConvex(IM_COL32(84, 90, 97, 255));   // the flat
      break; }
    case P_STRIP: {
      int n = p.v.at("count"), sh = p.v.at("shape"); const ImU32 pcb = IM_COL32(23, 25, 29, 255), tin = IM_COL32(211, 216, 220, 255); auto rect = [&](float x0, float y0, float x1, float y1, ImU32 k, float r = 0) { ImVec2 a = to(f(x0, y0)), b = to(f(x1, y1)); d->AddRectFilled({std::min(a.x, b.x), std::min(a.y, b.y)}, {std::max(a.x, b.x), std::max(a.y, b.y)}, k, r * s); };
      auto cap = [&](float x, float y) { rect(x - .5f, y - .9f, x + .5f, y + .9f, tin); rect(x - .5f, y - .45f, x + .5f, y + .45f, IM_COL32(195, 154, 98, 255)); };   // each LED has its little capacitor
      auto hole = [&](float x, float y) { d->AddCircleFilled(to(f(x, y)), 1.3f * s, PAPERY, 32); d->AddCircle(to(f(x, y)), 1.4f * s, tin, 32, .25f * s); };
      Box o = own(p); const float py[3] = {2.46f, 5, 7.54f};
      if (sh) {                                                // rings and panels come with a cable
        static const ImU32 lead[] = {IM_COL32(196, 48, 43, 255), IM_COL32(44, 150, 78, 255), IM_COL32(29, 31, 35, 255)};
        float r = sh == 1 ? ringR(n) + 1.5f : 0, cx = LEADS + r + 1.9f; for (int i = 0; i < 3; i++) { float e = sh == 1 ? cx - std::sqrt(r * r - (py[i] - 5) * (py[i] - 5)) : LEADS + 1.2f; ImVec2 a = to(f(2, py[i])), b = to(f(e, py[i])); d->AddLine(a, b, lead[i], 1 * s); }
        rect(0, .9f, 4.6f, 9.1f, IM_COL32(27, 29, 33, 255), .5f); rect(3.4f, 2.2f, 5.4f, 7.8f, IM_COL32(45, 48, 54, 255), .3f);
      }
      if (sh == 1) { float r = ringR(n); ImVec2 c = to(f(LEADS + r + 3.4f, 5)); d->AddCircle(c, r * s, pcb, 128, 6.8f * s); for (int i = 0; i < n; i++) { float a = (i + .5f) * 6.2832f / n - 1.5708f; ImVec2 q = to(f(LEADS + r + 3.4f + (r - .4f) * cosf(a), 5 + (r - .4f) * sinf(a))); d->AddCircleFilled(q, .5f * s, IM_COL32(195, 154, 98, 255), 12); } }
      else if (sh == 2) { rect(o.x0 + LEADS, o.y0, o.x1, o.y1, pcb, .3f); for (int i = 0; i < n; i++) { ImVec2 q = ledAt(p, i); cap(q.x + 3.6f > o.x1 - .6f ? q.x - 3.4f : q.x + 4.06f, q.y); } }
      else { rect(0, 0, o.x1, o.y1, pcb, .3f); for (int i = 0; i < n; i++) if (n != 8 || (i != 2 && i != 5)) { ImVec2 q = ledAt(p, i); rect(q.x - .9f, 1.4f, q.x + .9f, 2.4f, tin); rect(q.x - .45f, 1.4f, q.x + .45f, 2.4f, IM_COL32(195, 154, 98, 255)); } if (n == 8) { hole(ledAt(p, 2).x, 1.95f); hole(ledAt(p, 5).x, 1.95f); } }
      static const char *ln[] = {"5V", "DIN", "GND"}; if (!sh) for (int i = 0; i < 3; i++) { ImVec2 c = to(f(1.6f, py[i])); d->AddCircleFilled(c, .82f * s, tin); d->AddCircleFilled(c, .44f * s, IM_COL32(21, 24, 28, 255)); text(.85f, f(3.6f, py[i]), IM_COL32(242, 243, 244, 255), ln[i]); }
      else for (int i = 0; i < 3; i++) d->AddCircleFilled(to(f(1.6f, py[i])), .5f * s, tin);
      std::vector<uint8_t> b; if (l.run && p.pin[0] >= 0 && p.pin[0] < 49) { std::lock_guard<std::mutex> k(g_emu.m); b = g_emu.strip[p.pin[0]]; }
      for (int pass = 0; pass < 2; pass++) for (int i = 0; i < n; i++) {
        ImVec2 q = ledAt(p, i), c = to(f(q.x, q.y)); if (!pass) { pic(A_WS, [&](float x, float y) { return f(q.x - 2.5f + x, q.y - 2.5f + y); }); continue; }
        if ((int)b.size() < 3 * i + 3) break;
        int g = b[3 * i], r = b[3 * i + 1], u = b[3 * i + 2]; if (p.v.at("order")) std::swap(g, r); int m = std::max({r, g, u}); if (!m) continue;
        float v = std::pow(m / 255.f, .4f); ImU32 k = IM_COL32(r * 255 / m, g * 255 / m, u * 255 / m, 0);
        d->AddCircleFilled(c, 4.6f * s, k | (ImU32)(34 * v) << 24, 24); d->AddCircleFilled(c, 3.3f * s, k | (ImU32)(70 * v) << 24, 24); d->AddCircleFilled(c, 1.95f * s, k | (ImU32)(60 + 195 * v) << 24, 24); d->AddCircleFilled(c, .9f * s, IM_COL32(255, 255, 255, (int)(110 * v)), 16);
      }
      break; }
    case P_IRRX: pic(A_IRRX, f); if (l.run && ImGui::GetTime() < p.hot) d->AddCircleFilled(to(f(3.8f, 4.5f)), 1.2f * s, IM_COL32(255, 60, 50, 200)); break;
    case P_BAT: pic(A_BAT, f); if (p.v.at("charging")) { bool full = p.v.at("level") >= 100; shine(f(full ? 13.4f : 8.4f, 9.9f), full ? IM_COL32(70, 140, 255, 255) : IM_COL32(255, 70, 60, 255)); } break;
    case P_AMP: pic(A_AMP, f); if (g_pcmNow > 0) for (int k = 1; k <= 3; k++) d->AddCircle(to(f(36, 5)), (14 + k * 1.1f) * s, IM_COL32(116, 87, 255, 220 - k * 55), 0, .25f * s); break;
    case P_BUZZER: if (a_freq > 0) for (int k = 1; k <= 3; k++) d->AddCircle(to({p.x, p.y}), (6 + k * .8f) * s, IM_COL32(116, 87, 255, 220 - k * 55), 0, .2f * s); pic(A_BUZ, f); break;
    }
    if (p.type == P_BUTTON || p.type == P_BUZZER) for (auto &t : p.t().pad) if (t.kind == K_GND) d->AddCircleFilled(to(f(t.x, t.y)), .27f * s, IM_COL32(60, 63, 69, 255));
  }

  // Wires: power below, signals above, whatever the cursor is on over everything
  auto lane = [&](const Wire &q, ImU32 c, float w, ImU32 halo) {   // right angles with soft corners
    auto &v = q.pts; w = std::max(w * s, 1.2f); float hw = std::max(.24f * s, 1.2f);
    for (int k = (c >> 24) == 255 ? 0 : 1; k < 2; k++) {
      d->PathLineTo(to(v[0]));
      for (size_t i = 1; i + 1 < v.size(); i++) {
        ImVec2 a = v[i - 1], p = v[i], b = v[i + 1]; float la = hypotf(p.x - a.x, p.y - a.y), lb = hypotf(b.x - p.x, b.y - p.y), rr = std::min(.8f, std::min(la, lb) / 2);
        if (la < .01f || lb < .01f) continue;
        d->PathLineTo(to({p.x - (p.x - a.x) / la * rr, p.y - (p.y - a.y) / la * rr})); d->PathBezierQuadraticCurveTo(to(p), to({p.x + (b.x - p.x) / lb * rr, p.y + (b.y - p.y) / lb * rr}), 6);
      }
      d->PathLineTo(to(v.back())); d->PathStroke(k ? c : halo, 0, k ? w : w + hw);
    }
  };
  auto paths = livePaths();
  auto refOf = [&](const Wire &q) { return padRef(q.part, q.pad); };
  auto hot = [&](const Wire &q) { Ref r = refOf(q); if (q.net >= 1000) return look.power == q.net - 1000 || (r.ok() && look.ref == r); return look.ref == r || (look.gpio >= 0 && q.net == look.gpio + 1) || (look.ref.ok() && pinOf(look.ref) >= 0 && pinOf(look.ref) == pinOf(r)); };
  bool any = false; for (auto &q : paths) any |= hot(q);
  auto shade = [&](const Wire &q, bool h) {                    // its colour, faded while another one is looked at
    Ref r = refOf(q);
    ImU32 c = q.net >= 1000 || !r.ok() ? (q.net == 1001 ? IM_COL32(62, 65, 72, 255) : q.net == 1002 ? IM_COL32(150, 32, 40, 255) : IM_COL32(214, 58, 52, 255)) : colOf(g_p.parts[r.part], r.sig);
    c = wireCol(g_p.parts[q.part], q.pad, c);
    if (any && !h) { auto mix = [&](int sh) { return (ImU32)(((c >> sh & 255) * 42 + 236 * 58) / 100) << sh; }; c = mix(0) | mix(8) | mix(16) | 0xff000000u; }
    return c;
  };
  for (int pass = 0; pass < 3; pass++) for (auto &q : paths) {
    Ref r = refOf(q); bool h = hot(q), pw = q.net >= 1000; if (pass != (h ? 2 : pw ? 0 : 1) || (g_drag.kind == D_WIRE && g_drag.ref == r && r.ok())) continue;
    ImU32 c = shade(q, h);
    ImU32 halo = any && !h ? IM_COL32(186, 189, 194, 255) : DARK;
    if (!pw && busy(l, pinOf(r)) && (!any || h) && !screenOnly) lane(q, (c & 0x00ffffff) | 0x50000000, 1.15f, 0);
    lane(q, c, h ? .56f : pw ? .36f : .4f, halo);
    if (q.joined) { d->AddCircleFilled(to(q.pts.back()), .52f * s, halo); d->AddCircleFilled(to(q.pts.back()), .4f * s, c); } else d->AddCircleFilled(to(q.pts.back()), .27f * s, c);
  }
  for (auto r : refs()) {                                        // wire ends, and loose ends that can be picked up
    auto &p = g_p.parts[r.part]; ImU32 c = colOf(p, r.sig);
    int via = inLine(r);
    for (size_t n = 0; n < p.t().pad.size(); n++) if (auto &pd = p.t().pad[n]; pd.kind == r.sig) {
      c = wireCol(p, (int)n, colOf(p, r.sig)); Term t = termOf(p, pd); if (via >= 0) { d->AddCircleFilled(to(t.p), (look.ref == r ? .55f : .38f) * s, c); t = termOf(g_p.parts[via], PART[P_RES].pad[0]); }
      if (!onBoard(pinOf(r)) && !(g_drag.kind == D_WIRE && g_drag.ref == r)) { ImVec2 f = {t.p.x + Router::DX[t.dir] * 2.5f, t.p.y + Router::DY[t.dir] * 2.5f}; for (int k = 0; k < 2; k++) { d->AddLine(to(t.p), to(f), k ? c : DARK, (k ? .4f : .64f) * s); d->AddCircleFilled(to(f), (k ? .45f : .58f) * s, k ? c : DARK); } }
      d->AddCircleFilled(to(t.p), (look.ref == r ? .55f : .38f) * s, c);
    }
  }
  for (size_t i = 0; i < g_p.parts.size(); i++) if (auto &p = g_p.parts[i]; p.type == P_RES) for (int n = 0; n < 2; n++) {   // resistor legs nobody uses yet
    if (padRef((int)i, n).ok() || padRail(p, n) >= 0 || (g_drag.kind == D_LEG && g_drag.ref == Ref{(int)i, n})) continue;
    Term t = termOf(p, p.t().pad[n]); ImVec2 e = {t.p.x + Router::DX[t.dir] * 2, t.p.y + Router::DY[t.dir] * 2}; for (int k = 0; k < 2; k++) { ImU32 c = k ? IM_COL32(168, 172, 178, 255) : DARK; d->AddLine(to(t.p), to(e), c, (k ? .4f : .64f) * s); d->AddCircleFilled(to(e), (k ? .45f : .58f) * s, c); }
  }
  // A dot in the pin shows its level: red high, blue low, yellow busy
  if (l.run && !screenOnly) for (auto &h : hp) {
    int g = h.gpio; if (g >= 49 || (pinFunc(g, l.ps[g]).empty() && usersOf(g).empty())) continue;
    d->AddCircleFilled(to(h.p), .42f * s, IM_COL32(12, 13, 15, 255)); d->AddCircleFilled(to(h.p), .32f * s, busy(l, g) ? IM_COL32(248, 190, 66, 255) : l.ps[g].level ? IM_COL32(232, 88, 66, 255) : IM_COL32(74, 118, 168, 255));
  }
}

// ---------------------------------------------------------- editing parts

static void swapScreen(Part &p, int type) {                      // another size, on the same pins
  if (p.type == type) return;
  remember(); Box o = body(p); Part was = p; p.type = type; p.bend.clear(); p.col.clear(); p.v = PART[type].v;
  p.pin.assign(PART[type].sig.size(), -1); for (size_t i = 0; i < was.pin.size(); i++) if (auto k = PART[was.type].sig[i].prop) if (int n = sigBy(type, k); n >= 0) p.pin[n] = was.pin[i];
  if (isOled(type)) for (auto k : {"oled_addr", "color"}) p.v[k] = was.v[k];
  { // A bigger one may need room: nearest spot that is clear of the rest
    auto clear = [&] { Box b = body(p); if (b.hits(bodyB(), 5)) return false; for (auto &q : g_p.parts) if (&q != &p && b.hits(body(q), 3)) return false; return true; };
    p.x = p.y = 0; Box z = body(p); float dx = (o.x0 + o.x1 - z.x0 - z.x1) / 2, dy = (o.y0 + o.y1 - z.y0 - z.y1) / 2;
    for (int i = 0; i < 9000; i++) { float a = i * 2.39996f, r = .9f * std::sqrt((float)i); p.x = snap(dx + r * cosf(a)); p.y = snap(dy + r * sinf(a)); if (clear()) break; }
    fitView();
  }
  autoWire((int)(&p - &g_p.parts[0]));
  say(std::string("Now a ") + PART[type].title + " with an " + (isLcd(type) ? screenInfo(type).chip : type == P_OLED13 ? "SH1106" : "SSD1306") + ", on the same pins." + (g_emu.running ? " Press Apply and restart." : "")); changed();
}

static void addNew(int type, ImVec2 where, bool here) {
  if (Part *q = find(type)) if (q->type != type) { swapScreen(*q, type); return; }
  if (PART[type].single && find(type)) { say(std::string("There's already a ") + PART[type].title + " on the bench."); return; }
  remember(); Part p = makePart(type); freshName(p);
  if (type == P_BUTTON) {
    static const std::pair<const char *, const char *> n[] = {{"UP", "Up"}, {"DOWN", "Down"}, {"LEFT", "Left"}, {"RIGHT", "Right"}, {"OK", "Return"}, {"A", "X"}, {"B", "Z"}, {"X", "S"}, {"Y", "A"}, {"SELECT", "Backspace"}, {"START", "Space"}};
    for (auto &[a, k] : n) { bool taken = false; for (auto &q : g_p.parts) taken |= q.type == P_BUTTON && (q.name == a || q.key == k); if (!taken) { p.name = a; p.key = k; break; } }
    if (p.name.empty()) for (int n = 1; p.name.empty(); n++) { std::string t = "B" + std::to_string(n); bool taken = false; for (auto &q : g_p.parts) taken |= q.type == P_BUTTON && q.name == t; if (!taken) p.name = t; }
  }
  // The nearest free spot to where it was asked for
  Box all = bounds(); if (!here) where = {all.x1 + 14, (all.y0 + all.y1) / 2};
  auto clear = [&] { Box b = body(p); if (b.hits(bodyB(), 5)) return false; for (auto &q : g_p.parts) if (b.hits(body(q), 3)) return false; return true; };
  p.x = p.y = 0; Box z = body(p); ImVec2 mid = {(z.x0 + z.x1) / 2, (z.y0 + z.y1) / 2};
  for (int i = 0; i < 4000; i++) { float a = i * 2.39996f, r = .9f * std::sqrt((float)i); p.x = snap(where.x - mid.x + r * cosf(a)); p.y = snap(where.y - mid.y + r * sinf(a)); if (clear()) break; }
  // A resistor goes to the chosen part, or to the first LED that has none
  int host = -1;
  if (type == P_RES) {
    for (int k : g_sel) if (g_sel.size() == 1 && k >= 0 && g_p.parts[k].pin.size() == 1 && inLine({k, 0}) < 0) host = k;
    for (size_t k = 0; k < g_p.parts.size() && host < 0; k++) if (isLed(g_p.parts[k].type) && inLine({(int)k, 0}) < 0) host = (int)k;
    if (host >= 0 && !here) {                                    // in line with its pin if there is room, otherwise close by
      auto &h = g_p.parts[host]; const PadDef *q = nullptr; for (auto &pd : h.t().pad) if (pd.kind == 0) q = &pd;
      Term t = termOf(h, *q); float want[2] = {15.24f, 17.78f}; bool ok = false;
      static const int rot[4] = {2, 0, 3, 1};                    // so that its second leg faces the pin
      for (float w : want) if (!ok) { p.rot = rot[t.dir]; p.x = snap(t.p.x + Router::DX[t.dir] * w); p.y = snap(t.p.y + Router::DY[t.dir] * w); if (t.dir < 2) p.y = t.p.y; else p.x = t.p.x; ok = clear(); }
      if (!ok) for (int i = 0; i < 4000; i++) { float a = i * 2.39996f, r = .9f * std::sqrt((float)i); p.x = snap(t.p.x + Router::DX[t.dir] * 12 + r * cosf(a)); p.y = snap(t.p.y + Router::DY[t.dir] * 12 + r * sinf(a)); if (clear()) break; }
    }
  }
  g_p.parts.push_back(p); int i = (int)g_p.parts.size() - 1; autoWire(i); g_sel = {i};
  if (type == P_RES) {
    if (host >= 0) attach(i, {host, 0}, 0);
    say(host >= 0 ? p.name + " added in line with " + title({host, 0}) + ". Its value is under Settings." : p.name + " added. Drag one of its legs to a part's pin. Its value is under Settings."); changed(); if (!here) fitView(); return;
  }
  std::string s = std::string(PART[type].title) + " added"; bool all_ = true; for (int g : g_p.parts[i].pin) all_ &= g >= 0;
  if (isLed(type) && all_) say(s + " on " + pinAt(g_p.parts[i].pin[0]) + ". It needs a resistor: Add part > Resistor puts one in line."); else
  say(s + (all_ ? " and wired to free pins. The Wiring tab has the numbers for your code." : ". There weren't enough free pins, so some wires are loose.")); changed();
  Box b = drawn(); (void)b; if (!here) fitView();
}
static void removeSelected() {
  std::vector<int> v; for (int i : g_sel) if (i >= 0) v.push_back(i);
  if (v.empty()) { if (g_sel.count(-1)) say("The board stays. To use another one, pick it under Settings."); return; }
  remember(); std::sort(v.rbegin(), v.rend());
  for (int i : v) { if (g_p.parts[i].sent >= 0) g_emu.pin(g_p.parts[i].sent, false); g_p.parts.erase(g_p.parts.begin() + i); }
  g_sel.clear(); say(v.size() == 1 ? "Part deleted. Ctrl+Z brings it back." : std::to_string(v.size()) + " parts deleted. Ctrl+Z brings them back."); changed();
}
static void rotateSelected() {
  if (g_sel.empty()) return;
  remember();
  for (int i : g_sel) {
    auto mid = [&] { Box b = i < 0 ? bodyB() : body(g_p.parts[i]); return ImVec2((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2); };
    ImVec2 a = mid(); int &r = i < 0 ? g_p.rot : g_p.parts[i].rot; r = (r + 1) & 3; ImVec2 b = mid(); float &x = i < 0 ? g_p.x : g_p.parts[i].x, &y = i < 0 ? g_p.y : g_p.parts[i].y; x = snap(x + a.x - b.x); y = snap(y + a.y - b.y);
  }
  changed();
}
static void duplicateSelected() {
  std::vector<int> v; for (int i : g_sel) if (i >= 0 && !g_p.parts[i].t().single) v.push_back(i);
  if (v.empty()) { if (!g_sel.empty()) say("There can only be one of these on the bench."); return; }
  Box b{1e9f, 1e9f, -1e9f, -1e9f}; for (int i : v) { Box q = body(g_p.parts[i]); b = {std::min(b.x0, q.x0), std::min(b.y0, q.y0), std::max(b.x1, q.x1), std::max(b.y1, q.y1)}; }
  remember(); std::set<int> made; auto keep = g_undo;
  for (int i : v) { Part src = g_p.parts[i]; addNew(src.type, {src.x, src.y + b.y1 - b.y0 + 5}, true); g_p.parts.back().rot = src.rot; g_p.parts.back().v = src.v; made.insert((int)g_p.parts.size() - 1); }
  // Copied resistors belong to the copies
  std::map<int, int> twin; std::vector<int> c(made.begin(), made.end()); for (size_t k = 0; k < v.size(); k++) twin[v[k]] = c[k];
  for (int i : v) if (g_p.parts[i].type == P_RES) if (Ref t = targetOf(g_p.parts[i]); t.ok() && twin.count(t.part)) { t.part = twin[t.part]; attach(twin[i], t, g_p.parts[i].v["job"]); }
  g_undo = keep; g_sel = made; changed();
}
static int bendCount() { int n = 0; for (auto &p : g_p.parts) for (auto &[k, b] : p.bend) n += (int)b.size(); return n; }
static void straightenAll() { if (!bendCount()) return; remember(); for (auto &p : g_p.parts) p.bend.clear(); say("All wires are straight again. Ctrl+Z brings the bends back."); changed(); }
static float rateBench() { RouteJob j = describe(); j.quick = true; return tally(solve(j)); }   // lay all wires for the parts as they are now
static const bool g_rated = (g_rate = rateBench, true);
static void tidyUp() { if (g_p.parts.empty()) { say("Add some parts first."); return; } remember(); for (auto &p : g_p.parts) p.bend.clear(); tidy(); g_sel.clear(); fitView(); say("Parts rearranged around the board. Ctrl+Z puts them back."); changed(); }

static std::string partNote(int t) {
  if (isLcd(t)) return std::string(screenInfo(t).chip) + ", " + std::to_string(PART[t].v.at("width")) + " x " + std::to_string(PART[t].v.at("height"));
  return t == P_OLED91 ? "SSD1306, 128 x 32" : t == P_OLED ? "SSD1306, 128 x 64" : t == P_OLED13 ? "SH1106, 128 x 64" : t == P_BUTTON ? "Push button" : t == P_SD ? "SPI or SD_MMC" : t == P_POT ? "10k, analog" : t == P_JOY ? "KY-023, two axes and button" : t == P_ENC ? "KY-040 with button" : t == P_IRRX ? "VS1838B with a remote" : t == P_RES ? "Any value, 1/4 W" : t == P_IRTX ? "940 nm LED" : t == P_LED ? "5 mm, any colour" : t == P_STRIP ? "Strip, ring or panel" : t == P_BAT ? "LiPo with TP4056" : t == P_AMP ? "MAX98357A" : "Active or passive";
}
static bool addMenu(ImVec2 where, bool here) {
  static const std::vector<std::pair<const char *, std::vector<int>>> groups = {
    {"Colour screens", {P_LCD096, P_LCD114, P_LCD13, P_LCD, P_LCD154, P_LCD18, P_LCD19, P_LCD24, P_LCD24T, P_LCD28, P_LCD28T}},
    {"OLED screens", {P_OLED91, P_OLED, P_OLED13}},
    {"Controls", {P_BUTTON, P_POT, P_JOY, P_ENC, P_IRRX}},
    {"Lights and resistors", {P_LED, P_RES, P_STRIP, P_IRTX}},
    {"Sound, storage and power", {P_BUZZER, P_AMP, P_SD, P_BAT}}};
  bool done = false; const float W = g_phone ? ImGui::GetContentRegionAvail().x : 236, H = g_phone ? 46 : 42; const int cols = g_phone ? 1 : 3;
  for (auto &[name, types] : groups) {
    ImGui::SeparatorText(name);
    for (size_t n = 0; n < types.size(); n++) {
      int t = types[n]; Part *there = PART[t].single ? find(t) : nullptr; bool swap = there && there->type != t, taken = there && !swap;
      Art &a = artOf(t); if (!a.tried) loadArt(a);
      if (n % cols) ImGui::SameLine(0, 6);
      ImGui::PushID(t); ImVec2 p = ImGui::GetCursorScreenPos();
      if (ImGui::Selectable("##add", false, taken ? ImGuiSelectableFlags_Disabled : 0, {W, H})) { addNew(t, where, here); done = true; }
      ImDrawList *d = ImGui::GetWindowDrawList(); d->AddRectFilled({p.x + 2, p.y + 2}, {p.x + 60, p.y + H - 2}, taken ? IM_COL32(120, 123, 130, 255) : PAPERY, 5); float k = std::min(50 / a.w, 38 / a.h); SDL_Texture *x = nullptr; for (auto &m : a.mip) if (!x || m.first >= a.w * k * 2) x = m.second;
      if (x) d->AddImage((ImTextureID)(intptr_t)x, {p.x + 31 - a.w * k / 2, p.y + H / 2 - a.h * k / 2}, {p.x + 31 + a.w * k / 2, p.y + H / 2 + a.h * k / 2}, {0, 0}, {1, 1}, taken ? IM_COL32(255, 255, 255, 90) : IM_COL32_WHITE);
      d->AddText({p.x + 70, p.y + 6}, ImGui::GetColorU32(taken ? ImGuiCol_TextDisabled : ImGuiCol_Text), PART[t].title);
      d->AddText({p.x + 70, p.y + 23}, ImGui::GetColorU32(ImGuiCol_TextDisabled), (taken ? std::string("On the bench") : swap ? "Swap to this one" : partNote(t)).c_str());
      ImGui::PopID();
    }
  }
  return done;
}

static bool g_picture = false;                                   // asked for a picture of the schematic

static std::string fold(std::string s) { if (!g_phone) return s; size_t line = 0, gap = 0; for (size_t i = 0; i < s.size(); i++) { if (s[i] == '\n') { line = i + 1; gap = 0; } else if (s[i] == ' ') gap = i; if (i - line > 40 && gap) { s[gap] = '\n'; line = gap + 1; gap = 0; } } return s; }   // long hints in short lines
static bool g_long = false, g_cancel = false, g_noHand = false, g_moved = false;   // phone: a long press, a second finger that ends the drag, two fingers at work, and the view was moved by them
static int g_ctrlKey; static bool g_ctrlShift;   // Ctrl+key pressed this frame, taken from the key event so that a fast tap still counts
static void drawBench(ImVec2 org, ImVec2 size, ImFont *font, ImFont *big) {
  auto &io = ImGui::GetIO(); auto &P = g_p.parts;
  ImGui::SetCursorScreenPos(org);
  ImGui::InvisibleButton("bench", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
  bool hov = ImGui::IsItemHovered() && !g_noHand; if (g_drag.kind) hov = true;
  updateRoutes(g_drag.kind == D_PARTS || (g_drag.kind == D_BEND && g_drag.bend >= 0));
  { static ImVec2 was{0, 0}; if (was.x != size.x || was.y != size.y) { if (was.x > 0 && g_cam.z > 0 && g_phone) { if ((was.x > was.y) != (size.x > size.y) && fabsf(was.x - size.x) > 150) g_cam.z = 0; }   // turned over; a sheet opening leaves the view alone
    else if (was.x > 0 && g_cam.z > 0) g_cam.z *= std::min(size.x / was.x, size.y / was.y); was = size; } }
  static float fitted = 0; static uint64_t fitSeq = 0; if (g_moved) { g_moved = false; fitted = 0; }
  if (g_cam.z <= 0 || (fitted == g_cam.z && fitSeq != g_routes.seq && routesReady() && g_drag.kind == D_NONE)) {   // stay fitted until the paths are final
    Box b = drawn(); float m = 4; g_cam.z = std::clamp(std::min(size.x / (b.x1 - b.x0 + 2 * m), size.y / (b.y1 - b.y0 + 2 * m)), .5f, 16.f); g_cam.cx = (b.x0 + b.x1) / 2; g_cam.cy = (b.y0 + b.y1) / 2;
    if (routesReady()) fitted = 0; else fitted = g_cam.z;
    fitSeq = g_routes.seq;
  }
  float s = g_cam.z; ImVec2 o = {org.x + size.x / 2 - g_cam.cx * s, org.y + size.y / 2 - g_cam.cy * s};
  ImVec2 mw = {(io.MousePos.x - o.x) / s, (io.MousePos.y - o.y) / s};
  if (hov && io.MouseWheel != 0 && g_emu.running) if (int k = partAt(mw); k >= 0 && (P[k].type == P_BAT || onKnob(P[k], mw)) && P[k].type != P_IRRX && P[k].type != P_JOY) {   // the wheel turns what it is over
    auto &p = P[k]; int n = io.MouseWheel > 0 ? std::max(1, (int)(io.MouseWheel + .5f)) : std::min(-1, (int)(io.MouseWheel - .5f));
    if (p.type == P_POT) p.v["level"] = std::clamp(p.v["level"] + 20 * n, 0, 1000); if (p.type == P_BAT) p.v["level"] = std::clamp(p.v["level"] + n, 0, 100);
    if (p.type == P_ENC) { p.turned += n; if (p.pin[0] >= 0 && p.pin[1] >= 0 && p.pin[0] < 49 && p.pin[1] < 49) for (int i = 0; i < std::min(abs(n), 5); i++) { int8_t b[4] = {'E', (int8_t)p.pin[0], (int8_t)p.pin[1], (int8_t)(n > 0 ? 1 : -1)}; g_emu.tell(b, 4); } }
    io.MouseWheel = 0;
  }
  if (hov && io.MouseWheel != 0) { float z = std::clamp(s * std::pow(1.15f, io.MouseWheel), .8f, 60.f); g_cam.cx = mw.x - (mw.x - g_cam.cx) * s / z; g_cam.cy = mw.y - (mw.y - g_cam.cy) * s / z; g_cam.z = z; fitted = 0; s = z; o = {org.x + size.x / 2 - g_cam.cx * s, org.y + size.y / 2 - g_cam.cy * s}; }
  auto to = [&](ImVec2 p) { return ImVec2(o.x + p.x * s, o.y + p.y * s); };
  ImDrawList *d = ImGui::GetWindowDrawList();
  d->PushClipRect(org, {org.x + size.x, org.y + size.y}, true);
  d->AddRectFilled(org, {org.x + size.x, org.y + size.y}, PAPERY, 6);
  if (g_drag.kind == D_PARTS && g_drag.moved) for (float x = std::floor((org.x - o.x) / s / 5.08f) * 5.08f; x * s + o.x < org.x + size.x; x += 5.08f) for (float y = std::floor((org.y - o.y) / s / 5.08f) * 5.08f; y * s + o.y < org.y + size.y; y += 5.08f) d->AddCircleFilled(to({x, y}), 1.1f, IM_COL32(196, 200, 206, 255));

  // What's under the cursor
  auto hp = headers(); auto paths = livePaths(); Look look; int hotPin = -1, padPart = -1, padIdx = -1, over = hov ? partAt(mw) : -2; bool run = g_emu.running;
  const bool wiring = g_drag.kind == D_WIRE || g_drag.kind == D_PIN || g_drag.kind == D_LEG || g_drag.kind == D_TAP; int leg = -1, wire = -1, bend = -1;   // leg: resistor under the cursor, by one of its legs; wire, bend: into paths, and into its bends
  if (hov && (g_drag.kind == D_NONE || wiring) && (!g_phone || wiring || s >= 5.5f)) {          // pins need zooming in first on a phone
    float bd = wiring ? 1.6f : 1.05f; for (size_t i = 0; i < hp.size(); i++) { float q = hypotf(mw.x - hp[i].p.x, mw.y - hp[i].p.y); if (q < bd) { bd = q; hotPin = (int)i; } }
    float pb = g_drag.kind == D_PIN || g_drag.kind == D_LEG ? 2.2f : 1.0f;
    if (hotPin < 0) for (size_t i = 0; i < P.size(); i++) for (size_t k = 0; k < P[i].t().pad.size(); k++) {
      auto &pd = P[i].t().pad[k]; Term t = termOf(P[i], pd); float q = hypotf(mw.x - t.p.x, mw.y - t.p.y); if (g_drag.kind == D_LEG && (int)i == g_drag.ref.part) continue;
      Ref on = padRef((int)i, (int)k); if (pd.kind == K_RA ? !on.ok() || !onBoard(pinOf(on)) : pd.kind == K_RB ? !on.ok() && padRail(P[i], (int)k) < 0 : pd.kind >= 0 && !onBoard(pinOf(on)) && inLine(on) < 0) q = std::min(q, hypotf(mw.x - t.p.x - Router::DX[t.dir] * 2.5f, mw.y - t.p.y - Router::DY[t.dir] * 2.5f));
      if (q < pb) { pb = q; padPart = (int)i; padIdx = (int)k; }
    }
    if (hotPin >= 0) { int g = hp[hotPin].gpio; if (railG(g) >= 0) look.power = railG(g); else if (g != NC_) look.gpio = g; }
    else if (padPart >= 0) { look.ref = padRef(padPart, padIdx); look.power = padRail(P[padPart], padIdx); if (P[padPart].type == P_RES) leg = padPart; }
    else if (!wiring && over == -2) {
      float D = std::max(.75f, 4 / s); for (size_t i = 0; i < paths.size(); i++) { float e = distTo(paths[i], mw); if (e < D) { D = e; wire = (int)i; } }
      float B = std::max(1.1f, 7 / s); for (size_t i = 0; i < paths.size(); i++) if (wire < 0 || (int)i == wire) { auto h = handles(paths[i]); for (size_t k = 0; k < h.size(); k++) { float e = hypotf(h[k].x - mw.x, h[k].y - mw.y); if (e < B) { B = e; wire = (int)i; bend = (int)k; } } }
      if (wire >= 0) { look.ref = padRef(paths[wire].part, paths[wire].pad); look.power = padRail(P[paths[wire].part], paths[wire].pad); }
    }
  }
  if (g_drag.kind == D_WIRE) { look = {}; look.ref = g_drag.ref; }
  if (g_drag.kind == D_BEND && g_drag.ref.part < (int)P.size()) { look = {}; look.ref = padRef(g_drag.ref.part, g_drag.ref.sig); look.power = padRail(P[g_drag.ref.part], g_drag.ref.sig); }
  if (g_drag.kind == D_LEG && look.ref.ok() && (padPart < 0 || P[padPart].type == P_RES)) look = {};

  Look shown = look; if (g_drag.kind == D_PARTS || g_drag.kind == D_PAN || g_drag.kind == D_MARQUEE) shown = {};
  drawScene(d, o, s, big, shown, false, hov && !g_drag.kind ? mw : g_drag.kind == D_PRESS ? mw : ImVec2(-1e6f, 0), io.DisplayFramebufferScale.x);

  // Handles on the wire under the cursor: its bends, and the place where a new one would go
  if (wire >= 0 || g_drag.kind == D_BEND) {
    for (size_t i = 0; i < paths.size(); i++) if (g_drag.kind == D_BEND ? paths[i].part == g_drag.ref.part && paths[i].pad == g_drag.ref.sig : (int)i == wire) {
      auto h = handles(paths[i]); int hold = g_drag.kind == D_BEND ? g_drag.bend : bend; float r = std::max(.62f * s, 4.5f);
      for (size_t k = 0; k < h.size(); k++) { d->AddCircleFilled(to(h[k]), r + 1.5f, DARK); d->AddCircleFilled(to(h[k]), r, (int)k == hold ? KEY_DN : PAPER); }
      if (g_drag.kind != D_BEND && bend < 0) { ImVec2 n = mw; along(paths[i], mw, &n); d->AddCircleFilled(to(n), r * .8f + 1.5f, DARK); d->AddCircleFilled(to(n), r * .8f, KEY_DN); }
    }
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
  }
  // Pins that could take the wire, and pins with a problem
  for (size_t i = 0; i < hp.size(); i++) {
    int g = hp[i].gpio; ImVec2 c = to(hp[i].p); auto u = usersOf(g); bool clash = false; if (g < 49) for (size_t a = 0; a < u.size(); a++) for (size_t b = 0; b < a; b++) clash |= !canShare(u[a], u[b]);
    if (clash) d->AddCircle(c, .98f * s, IM_COL32(222, 74, 70, 255), 0, .3f * s);
    else if ((int)i == hotPin && g != NC_) d->AddCircle(c, .98f * s, KEY_DN, 0, .3f * s);
    else if (g_drag.kind == D_TAP && tapOk(P[g_drag.ref.part].t().pad[g_drag.ref.sig].kind, g)) d->AddCircle(c, .98f * s, IM_COL32(60, 190, 96, 255), 0, .3f * s);
    else if (g_drag.kind == D_WIRE && usable(g) && !(inputOnly(g) && sigOf(g_drag.ref).out)) { bool share = false; for (auto r : u) share |= canShare(r, g_drag.ref); if (u.empty() || share || g >= 49) d->AddCircle(c, .98f * s, share ? IM_COL32(60, 130, 220, 255) : IM_COL32(60, 190, 96, 255), 0, .3f * s); }
  }
  if (g_drag.kind == D_PIN) for (size_t i = 0; i < P.size(); i++) for (size_t k = 0; k < P[i].t().pad.size(); k++) if (auto &pd = P[i].t().pad[k]; tapOk(pd.kind, g_drag.gpio)) d->AddCircle(to(at(P[i], pd.x, pd.y)), .98f * s, padPart == (int)i && padIdx == (int)k ? KEY_DN : IM_COL32(60, 190, 96, 255), 0, .3f * s);
  if (g_drag.kind == D_PIN) for (auto r : refs()) for (auto &pd : P[r.part].t().pad) if (pd.kind == r.sig) d->AddCircle(to(at(P[r.part], pd.x, pd.y)), .98f * s, look.ref == r ? KEY_DN : IM_COL32(60, 190, 96, 255), 0, .3f * s);
  if (g_drag.kind == D_LEG) { for (size_t i = 0; i < P.size(); i++) for (auto &pd : P[i].t().pad) if (pd.kind >= 0) d->AddCircle(to(at(P[i], pd.x, pd.y)), .98f * s, look.ref == Ref{(int)i, pd.kind} ? KEY_DN : IM_COL32(60, 190, 96, 255), 0, .3f * s); for (auto &h : hp) if (h.gpio == V33 || h.gpio == GND_) d->AddCircle(to(h.p), .98f * s, IM_COL32(60, 190, 96, 255), 0, .3f * s); }
  // Selection, and parts on top of each other
  auto frame = [&](Box b, ImU32 c, float w) { d->AddRect(to({b.x0 - 1, b.y0 - 1}), to({b.x1 + 1, b.y1 + 1}), c, 1.2f * s, 0, w); };
  for (int i : g_sel) if (i < (int)P.size()) frame(i < 0 ? bodyB() : body(P[i]), KEY_DN, 2.2f);
  if (hov && !g_drag.kind && !look.any() && over >= -1 && !g_sel.count(over) && !(run && over >= 0 && (onCap(P[over], mw) || onGlass(P[over], mw) || onKnob(P[over], mw)))) frame(over < 0 ? bodyB() : body(P[over]), IM_COL32(120, 126, 136, 150), 1.5f);
  for (size_t i = 0; i < P.size(); i++) { Box a = body(P[i]); bool bad = a.hits(bodyB()); for (size_t j = 0; j < P.size(); j++) if (j != i) bad |= a.hits(body(P[j])); if (bad) frame(a, IM_COL32(222, 74, 70, 255), 2.2f); }

  // ---- starting something
  auto antenna = [&] {                                         // while Wi-Fi is up, the antenna opens the firmware's web page
    if (!run || over != -1) return 0; ImVec2 r = turn({mw.x - g_p.x, mw.y - g_p.y}, 4 - g_p.rot); r.x += g_p.b().xl; r.y += g_p.b().py; bool in = false;
    for (auto &q : g_p.b().tips) in |= q.t == "Antenna" && r.x >= q.x && r.x < q.x + q.w && r.y >= q.y && r.y < q.y + q.h;
    std::lock_guard<std::mutex> l(g_emu.m); return !in ? 0 : !g_emu.wifi.empty() ? g_emu.webPort : !g_emu.ap.empty() ? g_emu.apPort : 0;
  };
  auto cap = [&](int k) { auto &B = g_p.b(); ImVec2 c = k ? B.rst : B.boot; c = atB(c.x, c.y); return hov && fabsf(mw.x - c.x) < 2 && fabsf(mw.y - c.y) < 1.6f; };
  const bool rightClick = ImGui::IsMouseClicked(1) || g_long; if (g_long && g_drag.saved) g_long = false;
  if (!g_noHand && (ImGui::IsItemActivated() || g_long || (ImGui::IsItemHovered() && (rightClick || ImGui::IsMouseClicked(2))))) {
    ImGui::SetWindowFocus(); g_drag = {}; g_drag.from = g_drag.last = io.MousePos;
    if (ImGui::IsMouseClicked(2)) g_drag.kind = D_PAN;
    else if (rightClick) {
      if (leg >= 0 && targetOf(P[leg]).ok()) { remember(); std::string t = title(targetOf(P[leg])); attach(leg, {}, 0); say(P[leg].name + " disconnected from " + t + "."); changed(); }
      else if (wire >= 0) { g_menuWire = {paths[wire].part, paths[wire].pad, bend}; ImGui::OpenPopup("wiremenu"); }
      else if (g_phone && look.ref.ok()) { g_menuWire = {look.ref.part, padOf(look.ref), -1}; ImGui::OpenPopup("wiremenu"); }
      else if (look.ref.ok() && pinOf(look.ref) >= 0) connect(look.ref, -1);
      else if ((run || g_held) && over >= 0 && onCap(P[over], mw)) P[over].latch = !P[over].latch;
      else if (run && over >= 0 && P[over].type == P_JOY && onKnob(P[over], mw)) { g_drag.kind = D_KNOB; g_drag.ref = {over, 1}; P[over].sw = true; }
      else { if (over >= -1 && !g_sel.count(over)) g_sel = {over}; g_menuAt = mw; ImGui::OpenPopup(over >= -1 ? "partmenu" : "benchmenu"); }
    } else if (ImGui::IsMouseClicked(0)) {
      if (hotPin >= 0 && hp[hotPin].gpio != NC_) { int hg = hp[hotPin].gpio; auto u = usersOf(hg); if (hg < 49 && !u.empty()) { g_drag.kind = D_WIRE; g_drag.ref = u[0]; } else if (usable(hg)) { g_drag.kind = D_PIN; g_drag.gpio = hg; g_drag.hx = hotPin; } }
      else if (leg >= 0 && (padIdx == 1 || !look.ref.ok())) { g_drag.kind = D_LEG; g_drag.ref = {leg, padIdx}; }
      else if (wire >= 0) {
        auto &q = paths[wire]; auto *b = bendsOf(q.part, q.pad);
        if (bend >= 0 && b && ImGui::IsMouseDoubleClicked(0)) { remember(); b->erase(b->begin() + bend); if (b->empty()) P[q.part].bend.erase(q.pad); changed(); }
        else { g_drag.kind = D_BEND; g_drag.ref = {q.part, q.pad}; g_drag.bend = -1; g_drag.gpio = bend; if (b) g_drag.was = *b; if (bend >= 0) { auto h = handles(q); g_drag.off = {h[bend].x - mw.x, h[bend].y - mw.y}; } }
      }
      else if (padPart >= 0 && P[padPart].type != P_RES && railOf(P[padPart].t().pad[padIdx].kind) >= 0) { g_drag.kind = D_TAP; g_drag.ref = {padPart, padIdx}; }
      else if (look.ref.ok()) { g_drag.kind = D_WIRE; g_drag.ref = look.ref; }
      else if (run && over >= 0 && onCap(P[over], mw)) { g_drag.kind = D_PRESS; g_drag.ref = {over, 0}; P[over].mouse = true; }
      else if (run && over >= 0 && onGlass(P[over], mw)) { g_drag.kind = D_TOUCH; g_drag.ref = {over, 0}; }
      else if (run && over >= 0 && onKnob(P[over], mw)) { auto &p = P[over]; if (p.type == P_IRRX) g_remote = true; else { g_drag.kind = D_KNOB; g_drag.ref = {over, 0}; if (p.type == P_ENC) p.sw = true; } }
      else if (run && over == -1 && cap(0)) { g_drag.kind = D_PRESS; g_boot = true; int bp = g_p.chip().bootPin; auto u = usersOf(bp); if (u.empty() || P[u[0].part].type != P_BUTTON) g_emu.pin(bp, true); }
      else if (run && over == -1 && cap(1)) { g_drag.kind = D_PRESS; g_wantReset = true; }
      else if (int p = antenna(); p) { g_drag.kind = D_PRESS; openWeb(p); }
      else if (g_phone && over >= -1 && !g_sel.count(over)) { g_drag.kind = D_PAN; g_drag.gpio = over; g_drag.hx = 1; }   // a tap selects it, after that it can be dragged
      else if (over >= -1) {
        if (io.KeyShift || io.KeyCtrl) { if (g_sel.count(over)) g_sel.erase(over); else g_sel.insert(over); } else if (!g_sel.count(over)) g_sel = {over};
        g_drag.kind = D_PARTS; g_before = paths; for (int i : g_sel) g_drag.start.push_back({i, i < 0 ? ImVec2(g_p.x, g_p.y) : ImVec2(P[i].x, P[i].y)});
        for (auto &q : paths) if (auto b = bendsOf(q.part, q.pad)) { bool A = g_sel.count(q.part), B = g_sel.count(q.to >= 0 ? q.to : -1); if (A || B) for (size_t k = 0; k < b->size(); k++) { float t = along(q, (*b)[k]); g_drag.give.push_back({q.part, q.pad, (int)k, (*b)[k], (A ? 1 - t : 0) + (B ? t : 0)}); } }   // bends near a moved part go along, those at the other end stay
        if (over >= 0 && P[over].type == P_SD && ImGui::IsMouseDoubleClicked(0)) openFolder(g_sdDir);
      }
      else { g_drag.kind = io.KeyShift ? D_MARQUEE : D_PAN; }
    }
  }
  if (g_drag.kind && !g_drag.moved && hypotf(io.MousePos.x - g_drag.from.x, io.MousePos.y - g_drag.from.y) > 4) g_drag.moved = true;
  bool held = ImGui::IsMouseDown(g_drag.kind == D_PAN && ImGui::IsMouseDown(2) ? 2 : 0);
  bool cancel = g_drag.kind && g_drag.kind != D_PRESS && g_drag.kind != D_TOUCH && g_drag.kind != D_KNOB && (ImGui::IsKeyPressed(ImGuiKey_Escape) || (ImGui::IsMouseClicked(1) && held) || g_cancel);

  // ---- while it goes on
  ImVec2 delta = {(io.MousePos.x - g_drag.from.x) / s, (io.MousePos.y - g_drag.from.y) / s};
  if (g_phone && wiring && g_drag.moved && held) {                // a wire can be pulled past the edge of the view
    float sp = 260 * io.DeltaTime / s; const float m = 26; if (io.MousePos.x < org.x + m) g_cam.cx -= sp; if (io.MousePos.x > org.x + size.x - m) g_cam.cx += sp; if (io.MousePos.y < org.y + m) g_cam.cy -= sp; if (io.MousePos.y > org.y + size.y - m) g_cam.cy += sp; fitted = 0;
  }
  switch (g_drag.kind) {
  case D_TOUCH: { ImVec2 uv; if (g_drag.ref.part < (int)P.size()) { onGlass(P[g_drag.ref.part], mw, &uv); g_emu.touch(held && run, uv.x, uv.y); } break; }
  case D_KNOB: {
    if (g_drag.ref.part >= (int)P.size()) break;
    auto &p = P[g_drag.ref.part]; if (g_drag.ref.sig) held = ImGui::IsMouseDown(1);
    ImVec2 q = localOf(p, mw);
    if (p.type == P_POT && held && g_drag.moved) { float a = atan2f(q.x - 8.5f, -(q.y - 8.4f)) * 57.2958f, was = p.v["level"] * .3f - 150; if (fabsf(a - was) < 200) p.v["level"] = (int)((std::clamp(a, -150.f, 150.f) + 150) / .3f + .5f); }
    if (p.type == P_JOY) { if (!g_drag.ref.sig && held) { float x = (q.x - 17.4f) / 7, y = (q.y - 11.3f) / 7, r = std::max(1.f, hypotf(x, y)); p.jx = x / r; p.jy = y / r; } if (!held) p.jx = p.jy = 0, p.sw = false; }
    if (!held) { p.sw = false; if (p.type == P_POT) saveProject(); }
    break; }
  case D_PAN:
    if (g_drag.moved && held) { g_cam.cx -= (io.MousePos.x - g_drag.last.x) / s; g_cam.cy -= (io.MousePos.y - g_drag.last.y) / s; fitted = 0; }
    if (!held && !g_drag.moved && !cancel) { g_sel.clear(); if (g_drag.hx == 1) g_sel = {g_drag.gpio}; }
    break;
  case D_PARTS: {
    auto pull = [&](float dx, float dy) { for (auto &e : g_drag.give) if (auto b = bendsOf(e.part, e.pad); b && e.idx < (int)b->size()) (*b)[e.idx] = {e.at.x + dx * e.share, e.at.y + dy * e.share}; };
    if (cancel) { pull(0, 0); for (auto &[i, a] : g_drag.start) { (i < 0 ? g_p.x : P[i].x) = a.x; (i < 0 ? g_p.y : P[i].y) = a.y; } if (g_drag.saved) g_undo.pop_back(); }
    else if (g_drag.moved && held) {
      if (!g_drag.saved) { remember(); g_drag.saved = true; }
      float dx = std::round(delta.x / 1.27f) * 1.27f, dy = std::round(delta.y / 1.27f) * 1.27f;
      for (auto &[i, a] : g_drag.start) { (i < 0 ? g_p.x : P[i].x) = a.x + dx; (i < 0 ? g_p.y : P[i].y) = a.y + dy; }
      pull(dx, dy);
      if (!g_sel.count(-1)) for (auto &[i, a] : g_drag.start) if (i >= 0) P[i].y += level(P[i]);
      // Keep going when the edge of the view is reached
      float ex = io.MousePos.x < org.x + 12 ? -1 : io.MousePos.x > org.x + size.x - 12 ? 1 : 0, ey = io.MousePos.y < org.y + 12 ? -1 : io.MousePos.y > org.y + size.y - 12 ? 1 : 0, sp = 420 * io.DeltaTime;
      if (ex || ey) { g_cam.cx += ex * sp / s; g_cam.cy += ey * sp / s; g_drag.from.x -= ex * sp; g_drag.from.y -= ey * sp; fitted = 0; }
    }
    if (!held && g_drag.saved) {
      if (g_drag.start.size() == 1 && g_drag.start[0].first >= 0) if (int k = g_drag.start[0].first; P[k].type == P_RES && !targetOf(P[k]).ok()) {   // a loose resistor dropped on a wire goes into it
        Box b = body(P[k]); ImVec2 c = {(b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2}; float D = 2.6f; Ref t; for (auto &q : g_before) if (Ref r = padRef(q.part, q.pad); r.ok() && inLine(r) < 0) if (float e = distTo(q, c); e < D) { D = e; t = r; }
        if (t.ok()) { attach(k, t, 0); say(P[k].name + " is now in line with " + title(t) + "."); }
      }
      for (auto &p : P) if (p.type == P_RES) faceIt(p);
      if (g_undo.back() == pack(g_p)) g_undo.pop_back(); changed();
    }
    break; }
  case D_BEND: {
    int pt = g_drag.ref.part, pad = g_drag.ref.sig; if (pt >= (int)P.size()) break; auto &all = P[pt].bend;
    if (cancel) { if (g_drag.saved) { if (g_drag.was.empty()) all.erase(pad); else all[pad] = g_drag.was; g_undo.pop_back(); g_drag.bend = -1; } }
    else if (g_drag.moved && held) {
      if (!g_drag.saved) {
        remember(); g_drag.saved = true;
        if (g_drag.gpio >= 0) g_drag.bend = g_drag.gpio;                // an old bend, or a new one between its neighbours
        else { auto &b = all[pad]; int n = 0; ImVec2 f = {(g_drag.from.x - o.x) / s, (g_drag.from.y - o.y) / s}; for (auto &q : paths) if (q.part == pt && q.pad == pad) { float t = along(q, f); for (auto &e : b) n += along(q, e) < t; } b.insert(b.begin() + n, f); g_drag.bend = n; }
      }
      if (auto b = bendsOf(pt, pad); b && g_drag.bend < (int)b->size()) { ImVec2 e = {mw.x + g_drag.off.x, mw.y + g_drag.off.y}; e = {std::round(e.x / Router::st) * Router::st, std::round(e.y / Router::st) * Router::st}; (*b)[g_drag.bend] = e; }
      ImGui::SetTooltip("%s", "Let go to leave the bend here\nEsc to cancel");
    }
    if (!held && !cancel && g_drag.saved) { if (g_undo.back() == pack(g_p)) g_undo.pop_back(); changed(); }
    break; }
  case D_WIRE: {
    ImVec2 e = mw; int hg = hotPin >= 0 ? hp[hotPin].gpio : -1; bool ok = hg >= 0 && usable(hg) && !(inputOnly(hg) && sigOf(g_drag.ref).out); if (ok) e = hp[hotPin].p;
    Term t{}; for (auto &pd : P[g_drag.ref.part].t().pad) if (pd.kind == g_drag.ref.sig) t = termOf(P[g_drag.ref.part], pd); if (int r = inLine(g_drag.ref); r >= 0) t = termOf(P[r], PART[P_RES].pad[0]);
    int put = hotPin < 0 && padPart >= 0 && P[padPart].type == P_RES && !targetOf(P[padPart]).ok() ? padPart : -1; if (put >= 0) e = termOf(P[put], PART[P_RES].pad[1]).p;
    if (g_drag.moved) {
      float k = std::max(4.f, hypotf(e.x - t.p.x, e.y - t.p.y) * .4f); ImVec2 a = to(t.p), b = to({t.p.x + Router::DX[t.dir] * k, t.p.y + Router::DY[t.dir] * k}), f = to(e), g = ok ? to({e.x + Router::DX[hp[hotPin].dir] * k * .7f, e.y + Router::DY[hp[hotPin].dir] * k * .7f}) : f; ImU32 c = colOf(P[g_drag.ref.part], g_drag.ref.sig);
      d->AddBezierCubic(a, b, g, f, DARK, .8f * s); d->AddBezierCubic(a, b, g, f, c, .52f * s); d->AddCircleFilled(f, .55f * s, c);
      std::string tip = title(g_drag.ref) + "\n";
      if (ok && hg >= 49) { auto v = tie(g_drag.ref, hg).t; v[0] = (char)toupper(v[0]); tip += pinAt(hg) + "\n" + v; }
      else if (ok) { tip += pinAt(hg); for (auto r : usersOf(hg)) if (!(r == g_drag.ref)) tip += (canShare(r, g_drag.ref) ? "\nShares the bus with " : "\nSwaps with ") + title(r); if (auto n = pinNote(hg); n.t) tip += std::string("\n") + n.t; }
      else if (put >= 0) tip += "Put " + P[put].name + " in line";
      else if (hg >= 0 && hg < 49) tip += pinNote(hg).t ? pinNote(hg).t : "This pin can't be used";
      else tip += "Drop on a pin, or on empty space to disconnect\nEsc to cancel";
      ImGui::SetTooltip("%s", fold(tip).c_str());
    }
    if (!held && !cancel && g_drag.moved) { if (ok) connect(g_drag.ref, hg, hotPin); else if (put >= 0) { remember(); attach(put, g_drag.ref, 0); say(P[put].name + " is now in line with " + title(g_drag.ref) + "."); changed(); } else if (hotPin < 0) connect(g_drag.ref, -1); }
    break; }
  case D_LEG: {
    int r = g_drag.ref.part, n = g_drag.ref.sig; if (r >= (int)P.size()) break;
    Term t = termOf(P[r], PART[P_RES].pad[n]); ImVec2 e = mw; Ref now = targetOf(P[r]), aim = padPart >= 0 && P[padPart].type != P_RES ? look.ref : Ref{}; int hg = hotPin >= 0 ? hp[hotPin].gpio : -1, rail = hg == V33 ? 1 : hg == GND_ ? 2 : 0;
    if (hotPin >= 0) { e = hp[hotPin].p; if (auto u = usersOf(hg); railG(hg) < 0 && !u.empty()) aim = u[0]; }
    std::string tip = P[r].name + ", " + ohms(P[r].v["ohm"]) + "\n", what = aim.ok() ? "In line with " + title(aim) : rail ? std::string(rail == 1 ? "Pull-up to 3.3 V" : "Pull-down to ground") + (now.ok() ? " for " + title(now) : "") : "";
    if (g_drag.moved) {
      float k = std::max(4.f, hypotf(e.x - t.p.x, e.y - t.p.y) * .4f); ImVec2 a = to(t.p), b = to({t.p.x + Router::DX[t.dir] * k, t.p.y + Router::DY[t.dir] * k}), f = to(e); d->AddBezierCubic(a, b, f, f, DARK, .8f * s); d->AddBezierCubic(a, b, f, f, IM_COL32(168, 172, 178, 255), .52f * s);
      ImGui::SetTooltip("%s", (tip + (!what.empty() ? what : hg >= 0 && hg < 49 ? "No part is wired to this pin yet" : "Drop on a part's pin, or on 3.3 V or ground for a pull-up or pull-down")).c_str());
    }
    if (!held && !cancel && g_drag.moved) {
      if (aim.ok()) { remember(); attach(r, aim, 0); say(P[r].name + " is now in line with " + title(aim) + "."); changed(); }
      else if (rail && now.ok()) { remember(); attach(r, now, rail); say(P[r].name + " now pulls " + title(now) + (rail == 1 ? " up to 3.3 V." : " down to ground.")); changed(); }
      else if (rail) say("First drag a leg to the part's pin that " + P[r].name + " should pull.");
      else if (hotPin < 0 && now.ok()) { remember(); attach(r, {}, 0); say(P[r].name + " disconnected."); changed(); }
    }
    break; }
  case D_TAP: {
    int i = g_drag.ref.part, n = g_drag.ref.sig; if (i >= (int)P.size()) break;
    auto &pd = P[i].t().pad[n]; Term t = termOf(P[i], pd); int hg = hotPin >= 0 ? hp[hotPin].gpio : -1; bool ok = tapOk(pd.kind, hg); ImVec2 e = ok ? hp[hotPin].p : mw;
    if (g_drag.moved) {
      float k = std::max(4.f, hypotf(e.x - t.p.x, e.y - t.p.y) * .4f); ImVec2 a = to(t.p), b = to({t.p.x + Router::DX[t.dir] * k, t.p.y + Router::DY[t.dir] * k}), f = to(e), g = ok ? to({e.x + Router::DX[hp[hotPin].dir] * k * .7f, e.y + Router::DY[hp[hotPin].dir] * k * .7f}) : f; ImU32 c = pd.kind == K_GND ? IM_COL32(62, 65, 72, 255) : IM_COL32(214, 58, 52, 255);
      d->AddBezierCubic(a, b, g, f, DARK, .8f * s); d->AddBezierCubic(a, b, g, f, c, .52f * s); d->AddCircleFilled(f, .55f * s, c);
      ImGui::SetTooltip("%s\n%s", padTitle(i, n).c_str(), ok ? pinAt(hg).c_str() : hotPin >= 0 ? (pd.kind == K_GND ? "This one needs a ground pin" : "This one needs a supply pin") : "Drop on a supply or ground pin, or on empty space\nto use the handiest one. Esc to cancel");
    }
    if (!held && !cancel && g_drag.moved) { if (ok) tapTo(i, n, hotPin); else if (hotPin < 0) tapTo(i, n, -1); else say(pd.kind == K_GND ? "Ground wires only go to a GND pin." : "Supply wires only go to a supply pin.", true); }
    break; }
  case D_PIN: {
    ImVec2 a{}; int dir = 0; if (g_drag.hx >= 0 && g_drag.hx < (int)hp.size()) { a = hp[g_drag.hx].p; dir = hp[g_drag.hx].dir; } bool sup = padPart >= 0 && hotPin < 0 && tapOk(P[padPart].t().pad[padIdx].kind, g_drag.gpio);
    if (g_drag.moved) { float k = std::max(4.f, hypotf(mw.x - a.x, mw.y - a.y) * .4f); ImVec2 c1 = to({a.x + Router::DX[dir] * k, a.y + Router::DY[dir] * k}); d->AddBezierCubic(to(a), c1, to(mw), to(mw), DARK, .8f * s); d->AddBezierCubic(to(a), c1, to(mw), to(mw), cGRN, .52f * s);
      std::string t = pinAt(g_drag.gpio) + (sup ? " to " + padTitle(padPart, padIdx) : look.ref.ok() ? " to " + title(look.ref) : ": drop on a part's pin"); if (!sup && look.ref.ok() && g_drag.gpio >= 49) { auto v = tie(look.ref, g_drag.gpio).t; v[0] = (char)toupper(v[0]); t += "\n" + v; } ImGui::SetTooltip("%s", fold(t).c_str()); }
    if (!held && !cancel && g_drag.moved && sup) tapTo(padPart, padIdx, g_drag.hx);
    else if (!held && !cancel && g_drag.moved && look.ref.ok()) { if (inputOnly(g_drag.gpio) && sigOf(look.ref).out) say("GPIO 34 to 39 can only be inputs, so they can't drive this pin."); else connect(look.ref, g_drag.gpio, g_drag.hx); }
    break; }
  case D_MARQUEE: {
    ImVec2 a = g_drag.from, b = io.MousePos; d->AddRectFilled(a, b, IM_COL32(116, 87, 255, 36)); d->AddRect(a, b, KEY_DN, 0, 0, 1.5f);
    Box m = boxOf({(a.x - o.x) / s, (a.y - o.y) / s}, mw); g_sel.clear(); for (size_t i = 0; i < P.size(); i++) if (body(P[i]).hits(m)) g_sel.insert((int)i); if (bodyB().hits(m)) g_sel.insert(-1);
    break; }
  }
  g_drag.last = io.MousePos;
  if (g_drag.kind && (!held || cancel)) {
    if (g_drag.kind == D_PRESS) { if (g_drag.ref.ok() && g_drag.ref.part < (int)P.size()) P[g_drag.ref.part].mouse = false; if (g_boot) { g_boot = false; int bp = g_p.chip().bootPin; auto u = usersOf(bp); if (u.empty() || P[u[0].part].type != P_BUTTON) g_emu.pin(bp, false); } }
    g_drag = {};
  }

  // ---- said at the cursor
  if (hov && !g_phone && !g_drag.kind && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
    auto l = live(); std::string t;
    if (wire >= 0) {
      t = look.ref.ok() ? title(look.ref) + (pinOf(look.ref) >= 0 ? " to " + pinAt(pinOf(look.ref)) : "") : look.power >= 0 ? RAIL[look.power] : "Wire";
      t += bend >= 0 ? "\nDrag to move this bend, double-click to remove it" : "\nDrag to bend it"; t += "\nRight-click for colour and more";
    } else if (hotPin >= 0) {
      auto &h = hp[hotPin]; int g = h.gpio;
      if (g >= 49) { t = g == V33 ? "3.3 V supply" : g == GND_ ? "Ground" : g == V5 ? "5 V from USB" : g == RST_ ? "Reset pin, not a GPIO" : g == BAT_ ? "Battery input" : "Not connected"; if (auto n = printed(g)) t += std::string(" (") + n + ")"; if (g == RST_) t += "\nThe chip runs while this pin is high. Pulling it to ground restarts it,\nlike the " + std::string(printed(g)) + " button on the board."; if (g != NC_) { for (auto r : usersOf(g)) t += "\nWired to " + title(r); t += "\nDrag from here to a part's pin"; } }
      else {
        t = "GPIO " + pinName(g); if (l.run) { auto f = pinFunc(g, l.ps[g]); t += "\n" + (f.empty() ? std::string("Not used by the firmware") : f); auto &p = l.ps[g]; if (p.sig >= 500 && p.sig < 516) t += "  " + std::to_string(l.pf[p.sig - 500]) + " Hz, " + std::to_string((int)(l.pd[p.sig - 500] / 2.55f + .5f)) + "%"; else if (!isSignal(p)) t += p.level ? "\nHigh" : "\nLow"; }
        auto u = usersOf(g); for (auto r : u) t += "\nWired to " + title(r); if (auto n = pinNote(g); n.t) t += std::string("\n") + n.t;
        t += u.empty() ? (usable(g) ? "\nDrag from here to a part's pin" : "") : "\nDrag to another pin to move the wire";
      }
    } else if (leg >= 0 && !look.any()) t = P[leg].name + ", not connected\nDrag this leg to a part's pin";
    else if (leg >= 0 && padIdx == 1 && look.ref.ok()) t = P[leg].name + " to " + title(look.ref) + "\nDrag to another part's pin, or to 3.3 V or ground\nRight-click to disconnect";
    else if (leg >= 0 && look.power >= 0) t = P[leg].name + ": " + RAIL[look.power] + "\nDrag to a part's pin to put it in line";
    else if (padPart >= 0 && leg < 0 && P[padPart].t().pad[padIdx].kind < 0) { auto &p = P[padPart]; t = (p.type == P_BUTTON ? p.name + " button, " : p.type == P_BUZZER ? "Buzzer " : isLcd(p.type) ? "Screen " : isOled(p.type) ? "OLED " : p.type == P_SD ? "microSD " : nameOf(p) + ": ") + p.t().pad[padIdx].name; if (railOf(p.t().pad[padIdx].kind) >= 0) { int h = tapOf(padPart, padIdx); t += (h >= 0 ? " to " + pinAt(hp[h].gpio) : std::string()) + "\nDrag to pick a pin on the board"; } }
    else if (look.ref.ok()) t = pinOf(look.ref) < 0 ? title(look.ref) + ", not connected\nDrag it to a pin" : title(look.ref) + " to " + pinAt(pinOf(look.ref)) + "\nDrag to another pin, right-click to disconnect";
    else if (look.power >= 0) t = RAIL[look.power];
    else if (over >= 0) {
      auto &p = P[over];
      switch (p.type) {
      case P_BUTTON: t = p.name + " button"; if (!p.key.empty()) t += "\nKeyboard: " + p.key; if (onCap(p, mw) && run) t += "\nClick to press, right-click to hold down"; break;
      default: if (!isLcd(p.type)) break; t = std::string(p.t().title) + ", " + screenInfo(p.type).chip + ", " + std::to_string(p.v["width"]) + " x " + std::to_string(p.v["height"]); if (run) t += "\nBacklight " + std::to_string((int)(l.bl[0] / 2.55f + .5f)) + "%"; if (run && screenInfo(p.type).touch && onGlass(p, mw)) t += "\nClick or drag to touch"; break;
      case P_OLED: case P_OLED13: case P_OLED91: { char b[80]; snprintf(b, sizeof b, "%s, %s, 128 x %d\nI2C address 0x%02X", p.t().title, p.type == P_OLED13 ? "SH1106" : "SSD1306", p.type == P_OLED91 ? 32 : 64, p.v["oled_addr"]); t = b; break; }
      case P_SD: t = p.v["card"] ? "microSD card: the sdcard folder\nDouble-click to open it" : "microSD socket, no card in it"; break;
      case P_LED: { static const char *c[] = {"Red", "Green", "Yellow", "Blue", "White", "Orange"}; t = p.name + ": " + c[p.v["color"] % 6] + " LED"; { int r = inLine({over, 0}); t += r < 0 ? "\nNo resistor yet: Add part > Resistor" : "\n" + ohms(P[r].v["ohm"]) + " in line, about " + std::to_string((int)(ledMa(p, P[r].v["ohm"]) + .5f)) + " mA"; } if (run) t += "\n" + std::to_string((int)(pinBright(l, p.pin[0]) * 100 + .5f)) + "% on"; break; }
      case P_RES: { Ref k = targetOf(p); t = p.name + ": " + ohms(p.v["ohm"]) + " resistor"; if (k.ok()) t += p.v["job"] == 1 ? "\nPulls " + title(k) + " up to 3.3 V" : p.v["job"] == 2 ? "\nPulls " + title(k) + " down to ground" : "\nIn line with " + title(k); else t += "\nNot connected: drag a leg to a part's pin, or drop it on a wire"; break; }
      case P_POT: t = p.name + ": potentiometer, " + std::to_string(p.v["level"] / 10) + "%\n" + volts(p.v["level"] * 3.3f / 1000); if (run) t += "\nDrag the knob or use the mouse wheel"; break;
      case P_JOY: t = p.name + ": joystick"; if (run) t += "\nVRx " + volts(1.65f * (1 + p.jx)) + ", VRy " + volts(1.65f * (1 + p.jy)) + "\nDrag to tilt it, right-click to press it"; break;
      case P_ENC: t = p.name + ": rotary encoder"; if (run) t += "\nMouse wheel to turn, click to press"; break;
      case P_STRIP: t = p.name + ": " + std::to_string(p.v["count"]) + " WS2812 LEDs"; for (int i = 0; i < p.v["count"]; i++) { ImVec2 c = at(p, ledAt(p, i).x, ledAt(p, i).y); if (hypotf(c.x - mw.x, c.y - mw.y) < 3) { uint32_t k = stripRgb(p, i); char b[60]; snprintf(b, sizeof b, "\nLED %d: R %d, G %d, B %d", i, k >> 16, k >> 8 & 255, k & 255); t += b; } } break;
      case P_IRRX: t = "IR receiver, VS1838B"; if (run) t += "\nClick for the remote control"; break;
      case P_IRTX: { t = "IR transmitter"; std::lock_guard<std::mutex> k(g_emu.m); if (run && g_emu.irCount) t += "\nLast sent: " + g_emu.irSent; break; }
      case P_BAT: t = "LiPo battery, " + std::to_string(p.v["level"]) + "%, " + volts(cellMv(p) / 1000.f) + (p.v["charging"] ? ", charging" : "") + "\nBAT gives half of that: " + volts(cellMv(p) / 2000.f); if (run) t += "\nMouse wheel to change the charge"; break;
      case P_AMP: t = "MAX98357A amplifier and speaker"; if (run) t += g_pcmNow > 0 ? "\nPlaying, " + std::to_string(g_pcmNow) + " samples a second" : "\nSilent"; break;
      case P_BUZZER: { float f = a_freq; t = f > 0 ? "Buzzer, playing " + std::to_string((int)f) + " Hz" : p.v["active"] ? "Active buzzer" : "Passive buzzer"; break; }
      }
      if (!(run && (onCap(p, mw) || onGlass(p, mw) || onKnob(p, mw)))) t += "\nDrag to move";
    } else if (over == -1) {
      for (int k = 0; k < 2; k++) if (cap(k)) t = k ? "RST button: resets the board" : "BOOT button, reads low on GPIO " + pinName(g_p.chip().bootPin);
      ImVec2 r = turn({mw.x - g_p.x, mw.y - g_p.y}, 4 - g_p.rot); r.x += g_p.b().xl; r.y += g_p.b().py;
      if (t.empty()) for (auto &q : g_p.b().tips) if (r.x >= q.x && r.x < q.x + q.w && r.y >= q.y && r.y < q.y + q.h) {
        t = q.t; if (t == "Antenna" && run) { std::lock_guard<std::mutex> k(g_emu.m); if (!g_emu.wifi.empty()) t += "\nJoined \"" + g_emu.wifi + "\""; if (!g_emu.ap.empty()) t += "\nIts own network is \"" + g_emu.ap + "\""; if (!g_emu.wifi.empty() || !g_emu.ap.empty()) t += "\nClick to open the chip's web page"; }
        if (q.t != "@") break;
        t = std::string(g_p.chip().name) + " module"; for (int k = 0; k < 2; k++) if (l.run && l.rate[k] > 200) { char b[48]; snprintf(b, sizeof b, "\nBus %d: %.1f %s", k + 1, l.rate[k] > 1e6 ? l.rate[k] / 1e6 : l.rate[k] / 1e3, l.rate[k] > 1e6 ? "MB/s" : "kB/s"); t += b; }
        break;
      }
      if (t.empty()) t = std::string(g_p.b().title) + "\nDrag to move";
    }
    if (!t.empty()) ImGui::SetTooltip("%s", t.c_str());
  }
  if (P.empty() && !g_drag.kind) { const char *h = g_phone ? "Add parts with the Add button" : "Add parts with the Add part button, or right-click here"; ImVec2 m = font->CalcTextSizeA(16, 1e9f, 0, h); d->AddText(font, 16, {org.x + size.x / 2 - m.x / 2, org.y + size.y - 34}, IM_COL32(96, 100, 108, 255), h); }

  // ---- menus and keys
  if (ImGui::BeginPopup("partmenu")) {
    bool btn = false, part = false; for (int i : g_sel) { part |= i >= 0; btn |= i >= 0 && i < (int)P.size() && !P[i].t().single; }
    if (ImGui::MenuItem("Rotate", "R")) rotateSelected();
    if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, btn)) duplicateSelected();
    if (ImGui::MenuItem("Rewire to free pins", nullptr, false, part)) { remember(); for (int i : g_sel) if (i >= 0) { for (auto &g : P[i].pin) g = -1; } for (int i : g_sel) if (i >= 0) autoWire(i); say("Wired to free pins. Update the pin numbers in your code to match."); changed(); }
    if (ImGui::MenuItem("Settings")) g_showSettings = true;
    ImGui::Separator();
    if (ImGui::MenuItem("Delete", "Del", false, part)) removeSelected();
    ImGui::EndPopup();
  }
  if (ImGui::BeginPopup("wiremenu")) {
    auto &m = g_menuWire; if (m.part < 0 || m.part >= (int)P.size() || m.pad >= (int)P[m.part].t().pad.size()) ImGui::CloseCurrentPopup();
    else {
      auto &p = P[m.part]; Ref r = padRef(m.part, m.pad); auto b = bendsOf(m.part, m.pad);
      ImGui::TextDisabled("%s", r.ok() ? title(r).c_str() : padRail(p, m.pad) >= 0 ? RAIL[padRail(p, m.pad)] : "Wire");
      auto paint = [&](int k) { remember(); if (k < 0) p.col.erase(m.pad); else p.col[m.pad] = k; changed(); ImGui::CloseCurrentPopup(); };
      for (int k = 0; k < NWIRE; k++) { if (k % 6) ImGui::SameLine(0, 5); ImGui::PushID(k); if (ImGui::ColorButton("##c", ImGui::ColorConvertU32ToFloat4(WIRE[k].second), ImGuiColorEditFlags_NoTooltip | (p.col.count(m.pad) && p.col[m.pad] == k ? 0 : ImGuiColorEditFlags_NoBorder), {24, 24})) paint(k); if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", WIRE[k].first); ImGui::PopID(); }
      if (ImGui::MenuItem("Usual colour", nullptr, false, p.col.count(m.pad) > 0)) paint(-1);
      ImGui::Separator();
      if (ImGui::MenuItem("Remove this bend", nullptr, false, b && m.bend >= 0 && m.bend < (int)b->size())) { remember(); b->erase(b->begin() + m.bend); if (b->empty()) p.bend.erase(m.pad); changed(); b = nullptr; }
      else if (ImGui::MenuItem("Straighten this wire", nullptr, false, b != nullptr)) { remember(); p.bend.erase(m.pad); changed(); }
      if (p.t().pad[m.pad].kind < 0 && tapOf(m.part, m.pad) >= 0 && !r.ok() && ImGui::MenuItem("Use the handiest pin")) tapTo(m.part, m.pad, -1);
      if (ImGui::MenuItem("Disconnect", nullptr, false, r.ok() && pinOf(r) >= 0)) connect(r, -1);
    }
    ImGui::EndPopup();
  }
  if (ImGui::BeginPopup("benchmenu")) {
    if (ImGui::MenuItem("Straighten all wires", nullptr, false, bendCount() > 0)) straightenAll();
    ImGui::Separator();
    if (ImGui::BeginMenu("Add part")) { if (addMenu(g_menuAt, true)) ImGui::CloseCurrentPopup(); ImGui::EndMenu(); }
    if (ImGui::MenuItem("Tidy")) tidyUp();
    if (ImGui::MenuItem("Show everything", "F")) fitView();
    if (ImGui::MenuItem("Select all", "Ctrl+A")) { g_sel.clear(); for (int i = -1; i < (int)P.size(); i++) g_sel.insert(i); }
    if (ImGui::MenuItem("Save picture")) g_picture = true;
    ImGui::EndPopup();
  }
  if (!io.WantTextInput && !g_drag.kind && g_bind < 0) {
    auto plain = [&](ImGuiKey k, const char *n) { if (io.KeyCtrl || !ImGui::IsKeyPressed(k, false)) return false; if (run) for (auto &p : P) if (p.type == P_BUTTON && p.key == n) return false; return true; };   // a key bound to a button belongs to the firmware
    if (g_ctrlKey == 'z') { if (g_ctrlShift) restore(g_redo, g_undo, "redo"); else restore(g_undo, g_redo, "undo"); g_sel.clear(); }
    if (g_ctrlKey == 'y') { restore(g_redo, g_undo, "redo"); g_sel.clear(); }
    if (g_ctrlKey == 'd') duplicateSelected();
    if (g_ctrlKey == 'a') { g_sel.clear(); for (int i = -1; i < (int)P.size(); i++) g_sel.insert(i); }
    if (plain(ImGuiKey_R, "R")) rotateSelected();
    if (plain(ImGuiKey_F, "F")) fitView();
    if (plain(ImGuiKey_Delete, "Delete")) removeSelected();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) g_sel.clear();
  }
  d->PopClipRect();
}

// ---------------------------------------------------------- remote control

static void remoteWindow() {
  if (!g_remote) return;
  Part *p = find(P_IRRX); if (!p || !g_emu.running) { g_remote = false; return; }
  struct K { const char *t; int c; }; static const K k[21] = {{"CH-", 0x45}, {"CH", 0x46}, {"CH+", 0x47}, {"|<<", 0x44}, {">>|", 0x40}, {"> ||", 0x43}, {"-", 0x07}, {"+", 0x15}, {"EQ", 0x09}, {"0", 0x16}, {"100+", 0x19}, {"200+", 0x0D}, {"1", 0x0C}, {"2", 0x18}, {"3", 0x5E}, {"4", 0x08}, {"5", 0x1C}, {"6", 0x5A}, {"7", 0x42}, {"8", 0x52}, {"9", 0x4A}};
  if (g_phone) { ImVec2 v = ImGui::GetIO().DisplaySize; ImGui::SetNextWindowPos({v.x / 2, v.x > v.y ? v.y / 2 : v.y - 90}, ImGuiCond_Always, {.5f, v.x > v.y ? .5f : 1.f}); }
  else { ImVec2 m = ImGui::GetIO().MousePos, v = ImGui::GetIO().DisplaySize; ImGui::SetNextWindowPos({std::clamp(m.x + 40, 0.f, std::max(0.f, v.x - 260)), std::clamp(m.y - 120, 90.f, std::max(90.f, v.y - 400))}, ImGuiCond_Appearing); }
  if (ImGui::Begin("Remote control", &g_remote, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
    static double next = 0; static int held = -1; int now = -1;
    auto send = [&](int c, bool again) { uint32_t a = p->v["addr"] & 255, v = a | (~a & 255) << 8 | (uint32_t)c << 16 | (uint32_t)(~c & 255) << 24; uint8_t b[7] = {'I', (uint8_t)p->pin[0], again, (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; if (p->pin[0] >= 0) g_emu.tell(b, 7); p->hot = (float)ImGui::GetTime() + .15f; };
    for (int i = 0; i < 21; i++) { if (i % (g_phone && ImGui::GetIO().DisplaySize.x > ImGui::GetIO().DisplaySize.y ? 7 : 3)) ImGui::SameLine(0, 8); ImGui::PushID(i); ImGui::Button(k[i].t, {64, 34}); if (ImGui::IsItemActive()) now = i; if (ImGui::IsItemHovered() && !g_phone) ImGui::SetTooltip("NEC command 0x%02X", k[i].c); ImGui::PopID(); }
    if (now >= 0 && now != held) { send(k[now].c, false); next = ImGui::GetTime() + .25; } else if (now >= 0 && ImGui::GetTime() > next) { send(k[now].c, true); next = ImGui::GetTime() + .16; }
    held = now;
    int a = p->v["addr"]; ImGui::SetNextItemWidth(g_phone ? 150 : 92); if (ImGui::InputInt("Address", &a, 1, 16, ImGuiInputTextFlags_CharsHexadecimal)) p->v["addr"] = a & 255;
    if (p->pin[0] < 0) ImGui::TextWrapped("The receiver isn't wired to a pin.");
  }
  ImGui::End();
}

// ---------------------------------------------------------------- timeline

static void drawSignals(float height, ImFont *mono) {
  static int span = 1; bool &pause = g_freeze; static int64_t end = 0;
  static const int64_t spans[] = {5000, 50000, 500000, 5000000};
  static const char *names[] = {"5 ms", "50 ms", "500 ms", "5 s"};
  static std::vector<Edge> snap[49];
  ImGui::BeginChild("sig", {0, height}, 0, ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar);
  if (!g_phone) { ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted("Signals"); ImGui::SameLine(0, 14); }
  for (int i = 0; i < 4; i++) { if (ImGui::RadioButton(names[i], span == i)) span = i; ImGui::SameLine(); }
  if (ImGui::Button(pause ? "Continue" : "Freeze")) pause = !pause;
  if (!g_phone) ImGui::SameLine(); ImGui::TextDisabled(pause ? "Drag to look back" : "Freeze to inspect");
  if (!pause) {
    std::lock_guard<std::mutex> l(g_emu.m);
    end = g_emu.nowUs;
    if (g_emu.running) end += std::min<int64_t>(40000, std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - g_emu.nowAt).count()) - 40000;
    for (auto n : refs()) { int g = pinOf(n); if (g >= 0 && g < 49) {
      // Only what can be seen, plus the edge before it
      auto &e = g_emu.edges[g]; auto a = std::lower_bound(e.begin(), e.end(), end - spans[3] - 100000, [](const Edge &x, int64_t t) { return x.t < t; });
      if (a != e.begin()) --a;
      snap[g].assign(a, e.end()); } }
  }
  ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(7, 10, 30, 255));
  ImGui::BeginChild("sigrows", {0, 0});
  auto *d = ImGui::GetWindowDrawList(); auto &io = ImGui::GetIO();
  ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, lab = 128, rh = 19; int n = 0;
  int64_t sp = spans[span], t0 = end - sp; double k = (w - lab - 8) / (double)sp;
  PinState ps[49]; uint32_t pf[16]; int pd[16]; { std::lock_guard<std::mutex> l(g_emu.m); std::copy(g_emu.pins, g_emu.pins + 49, ps); std::copy(g_emu.pwmFreq, g_emu.pwmFreq + 16, pf); std::copy(g_emu.pwmDuty, g_emu.pwmDuty + 16, pd); }
  std::vector<Ref> rows; for (int t = 0; t < 10; t++) for (auto r : refs()) if (wireRank(g_p.parts[r.part].type) == t && usersOf(pinOf(r)).size() && usersOf(pinOf(r))[0] == r) rows.push_back(r);
  for (auto net : rows) {
    int g = pinOf(net); if (g > 48) continue;
    float y = p.y + 4 + n * rh, hi = y + 3, lo = y + rh - 5, x0 = p.x + lab; n++;
    if (!ImGui::IsRectVisible({p.x, y}, {p.x + w, y + rh})) continue;
    char l[40]; snprintf(l, sizeof l, "%2d %s", g, macroOf(g_p.parts[net.part], net.sig).c_str());
    d->AddText(mono, 12, {p.x + 8, y + 1}, IM_COL32(196, 198, 204, 255), l);
    auto &e = snap[g]; ImU32 c = colOf(g_p.parts[net.part], net.sig); const PinState &s = ps[g];
    if (s.sig == 301 || s.sig == 303 || s.sig == 103 || s.sig == 68 || s.miso2 || s.miso3) { d->AddText(mono, 12, {x0, y + 1}, IM_COL32(120, 123, 130, 255), "data, see clock"); continue; }
    if (g_p.b().chip == S3 && s.sig >= 172 && s.sig <= 213) { d->AddText(mono, 12, {x0, y + 1}, IM_COL32(120, 123, 130, 255), "SD_MMC, not traced"); continue; }
    if (s.sig >= 500 && s.sig < 516) { char b[48]; snprintf(b, sizeof b, "PWM %u Hz  %.0f%%", pf[s.sig - 500], pd[s.sig - 500] / 2.55); d->AddText(mono, 12, {x0, y + 1}, c, b); continue; }
    auto it = std::upper_bound(e.begin(), e.end(), t0, [](int64_t t, const Edge &x) { return t < x.t; });
    bool lv = it != e.begin() ? (it - 1)->level : it != e.end() ? !it->level : (isSignal(s) ? false : s.level);
    float x = x0;
    for (; it != e.end() && it->t <= end; ++it) {
      float nx = x0 + (float)((it->t - t0) * k);
      if (nx - x < 1.f) { if (it->level != lv) { d->AddRectFilled({x, hi}, {x + 1.5f, lo}, c); } lv = it->level; continue; }   // too fast to separate
      d->AddLine({x, lv ? hi : lo}, {nx, lv ? hi : lo}, c, 1.5f);
      if (it->level != lv) d->AddLine({nx, hi}, {nx, lo}, c, 1.5f);
      if (lv && isSignal(s)) d->AddRectFilled({x, hi}, {nx, lo}, (c & 0x00ffffff) | 0x60000000);
      lv = it->level; x = nx;
    }
    if (lv && isSignal(s)) d->AddRectFilled({x, hi}, {p.x + w - 8, lo}, (c & 0x00ffffff) | 0x60000000);
    d->AddLine({x, lv ? hi : lo}, {p.x + w - 8, lv ? hi : lo}, c, 1.5f);
  }
  ImGui::InvisibleButton("sigarea", {std::max(w, 50.f), n * rh + 10});
  if (ImGui::IsItemActive() && pause) end -= (int64_t)(io.MouseDelta.x / k);
  static float mark = -1;
  if (ImGui::IsItemHovered() && io.MousePos.x > p.x + lab) {
    d->AddLine({io.MousePos.x, p.y}, {io.MousePos.x, p.y + n * rh + 8}, IM_COL32(232, 231, 227, 120), 1);
    if (ImGui::IsMouseClicked(1)) mark = mark < 0 ? io.MousePos.x : -1;
    if (mark >= 0) { d->AddLine({mark, p.y}, {mark, p.y + n * rh + 8}, KEY_DN, 1); double us = std::fabs(io.MousePos.x - mark) / k; ImGui::SetTooltip(us < 1000 ? "%.0f us" : "%.2f ms", us < 1000 ? us : us / 1000); }
    else if (pause) ImGui::SetTooltip("Right-click to measure from here");
  }
  ImGui::EndChild(); ImGui::PopStyleColor(); ImGui::EndChild();
}

// ------------------------------------------------------------------- tabs

static void pinTable() {
  PinState ps[49]; uint32_t pf[16]; int pd[16]; bool run = g_emu.running;
  { std::lock_guard<std::mutex> l(g_emu.m); std::copy(g_emu.pins, g_emu.pins + 49, ps); std::copy(g_emu.pwmFreq, g_emu.pwmFreq + 16, pf); std::copy(g_emu.pwmDuty, g_emu.pwmDuty + 16, pd); }
  if (!ImGui::BeginTable("pins", 4, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg)) return;
  ImGui::TableSetupScrollFreeze(0, 1);
  ImGui::TableSetupColumn("GPIO", ImGuiTableColumnFlags_WidthStretch, 0.8f); ImGui::TableSetupColumn("Wired to", ImGuiTableColumnFlags_WidthStretch, 1.3f);
  ImGui::TableSetupColumn("Firmware", ImGuiTableColumnFlags_WidthStretch, 1.2f); ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch, 0.9f); ImGui::TableHeadersRow();
  for (int g = 0; g < 49; g++) {
    if (!usable(g)) continue;
    auto u = usersOf(g); const PinState &p = ps[g]; std::string f = run ? pinFunc(g, p) : "";
    if (u.empty() && f.empty()) continue;
    ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::TextUnformatted(pinName(g).c_str());
    ImGui::TableNextColumn(); { std::string w; for (auto x : u) w += (w.empty() ? "" : ", ") + title(x); ImGui::TextUnformatted(w.c_str()); }
    ImGui::TableNextColumn(); if (run && !u.empty() && f.empty()) ImGui::TextColored({1, .63f, .48f, 1}, "not set up"); else ImGui::TextUnformatted(f.c_str());
    ImGui::TableNextColumn();
    if (!run) continue;
    if (p.sig >= 500 && p.sig < 516) ImGui::Text("%.0f%%", pd[p.sig - 500] / 2.55);
    else if (isSignal(p) || f.rfind("UART", 0) == 0 || f == "PSRAM" || f == "Flash") ImGui::TextUnformatted("");
    else ImGui::TextUnformatted(p.level ? "High" : "Low");
  }
  for (auto &f : SPECIAL) if (auto u = usersOf(f.first); !u.empty() && onBoard(f.first)) {
    ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::TextUnformatted(pinAt(f.first).c_str()); ImGui::TableNextColumn(); std::string w; for (auto x : u) w += (w.empty() ? "" : ", ") + title(x); ImGui::TextUnformatted(w.c_str());
    ImGui::TableNextColumn(); ImGui::TextDisabled("not a GPIO"); ImGui::TableNextColumn(); if (run || g_held) ImGui::TextUnformatted(f.first == GND_ || (f.first == RST_ && g_held) ? "Low" : "High");
  }
  ImGui::EndTable();
}

static void wiringTab(std::string &cache, size_t &len, ImFont *mono) {
  if (ImGui::Button("Copy as pins.h")) { ImGui::SetClipboardText(pinsHeader().c_str()); say("Pin definitions copied. Paste them into a pins.h file."); }
  ImGui::SameLine();
  if (ImGui::Button("Rewire all")) { remember(); for (auto &p : g_p.parts) { for (auto &g : p.pin) g = -1; p.tap.clear(); } autoWireAll(); say("Everything is wired to the best free pins. Update the pin numbers in your code to match."); changed(); }
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Picks trouble-free pins for every part on this board");
  ImGui::SeparatorText("Pin checks");
  auto cs = checks();
  ImGui::BeginChild("checks", {0, ImGui::GetContentRegionAvail().y * 0.6f});
  if (cs.empty()) ImGui::TextUnformatted("No problems found.");
  static const char *tag[3] = {"Note", "Careful", "Won't work"}; static const ImVec4 col[3] = {{.62f, .7f, .8f, 1}, {.97f, .75f, .3f, 1}, {1, .5f, .42f, 1}};
  for (auto &c : cs) { ImGui::TextColored(col[c.level], "%s", tag[c.level]); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(c.text.c_str()); ImGui::PopTextWrapPos(); ImGui::Spacing(); }
  ImGui::EndChild();
  ImGui::SeparatorText("Seen while running");
  logView("notes", g_emu.notes, cache, len, 0, mono);
}
