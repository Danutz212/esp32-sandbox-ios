// The phone version: the same app, laid out for fingers. Included by main.cpp.
//
// ImGui knows one pointer, which is enough for menus and the bench. The game controls need several
// fingers at once, so they are followed here.
#include "plat.h"

struct Finger { ImVec2 at, from; int owner = 0; Uint32 since = 0; };   // owner: what it started on. 0: not decided yet, -1: nothing to do with the controls
static std::map<int64_t, Finger> g_fing;
static int g_lift = 0;   // counts down to when the finger that was lifted points at nothing any more
static int g_page = 0; static float g_safe[4];                  // page: play, bench, serial, pins, settings; safe: space lost to the notch and the home bar
static bool g_sheet = false;                                    // the list of projects is open
enum { ICO_PLAY, ICO_BENCH, ICO_SERIAL, ICO_PINS, ICO_SET, ICO_POWER, ICO_RESET, ICO_MORE, ICO_X };

static void phoneEvent(const SDL_Event &e) {
  auto &io = ImGui::GetIO(); auto k = (int64_t)e.tfinger.fingerId; ImVec2 p = {e.tfinger.x * io.DisplaySize.x, e.tfinger.y * io.DisplaySize.y};
  if (e.type == SDL_FINGERDOWN) g_fing[k] = {p, p, 0, SDL_GetTicks()};
  if (e.type == SDL_FINGERMOTION && g_fing.count(k)) g_fing[k].at = p;
  if (e.type == SDL_FINGERUP) { g_fing.erase(k); if (g_fing.empty()) g_lift = 2; }
}

// Scroll lists by dragging them, with some glide after letting go
static void fingerScroll() {
  static ImGuiWindow *w = nullptr; static float last = 0, v = 0; static bool on = false; auto &io = ImGui::GetIO(); ImGuiContext &g = *ImGui::GetCurrentContext();
  if (g_fing.size() == 1) {
    auto &f = g_fing.begin()->second;
    if (!on && f.owner <= 0 && fabsf(f.at.y - f.from.y) > 9 && fabsf(f.at.y - f.from.y) > fabsf(f.at.x - f.from.x) * 1.2f) {
      ImGuiWindow *x = nullptr; for (int i = g.Windows.Size - 1; i >= 0 && !x; i--) { auto *q = g.Windows[i]; if ((q->Active || q->WasActive) && !q->Hidden && q->ScrollMax.y > 0 && !(q->Flags & ImGuiWindowFlags_NoScrollWithMouse) && q->OuterRectClipped.Contains(f.from)) x = q; }
      if (x && g.HoveredWindow && (g.HoveredWindow->RootWindow == x->RootWindow || g.HoveredWindow == x)) { on = true; w = x; last = f.at.y; v = 0; ImGui::ClearActiveID(); }
    }
    if (on) { float d = last - f.at.y; last = f.at.y; ImGui::SetScrollY(w, std::clamp(w->Scroll.y + d, 0.f, w->ScrollMax.y)); v = v * .6f + d / std::max(io.DeltaTime, .004f) * .4f; ImGui::ClearActiveID(); }
  } else if (on) { on = false; }
  else if (g_fing.empty() && w && fabsf(v) > 20) { bool there = false; for (auto *q : g.Windows) there |= q == w; if (there && (w->Active || w->WasActive)) ImGui::SetScrollY(w, std::clamp(w->Scroll.y + v * io.DeltaTime, 0.f, w->ScrollMax.y)); v *= std::pow(.04f, io.DeltaTime); }
  else if (!g_fing.empty()) v = 0;
}

static void icon(ImDrawList *d, int k, ImVec2 c, float r, ImU32 q) {
  auto P = [&](float x, float y) { return ImVec2(c.x + x * r, c.y + y * r); }; float w = std::max(1.6f, r * .17f);
  switch (k) {
  case ICO_PLAY: d->AddRect(P(-1, -.6f), P(1, .6f), q, r * .5f, 0, w); d->AddLine(P(-.68f, 0), P(-.2f, 0), q, w); d->AddLine(P(-.44f, -.24f), P(-.44f, .24f), q, w); d->AddCircleFilled(P(.3f, .14f), r * .13f, q); d->AddCircleFilled(P(.62f, -.14f), r * .13f, q); break;
  case ICO_BENCH: d->AddRect(P(-.55f, -.55f), P(.55f, .55f), q, r * .14f, 0, w); for (int i = -1; i <= 1; i++) { float t = i * .34f; d->AddLine(P(t, -.95f), P(t, -.55f), q, w); d->AddLine(P(t, .55f), P(t, .95f), q, w); d->AddLine(P(-.95f, t), P(-.55f, t), q, w); d->AddLine(P(.55f, t), P(.95f, t), q, w); } break;
  case ICO_SERIAL: d->AddRect(P(-1, -.75f), P(1, .75f), q, r * .2f, 0, w); d->AddLine(P(-.6f, -.3f), P(-.25f, 0), q, w); d->AddLine(P(-.25f, 0), P(-.6f, .3f), q, w); d->AddLine(P(0, .32f), P(.55f, .32f), q, w); break;
  case ICO_PINS: for (int i = -1; i <= 1; i++) { d->AddCircle(P(-.65f, i * .62f), r * .2f, q, 0, w); d->AddLine(P(-.25f, i * .62f), P(1, i * .62f), q, w); } break;
  case ICO_SET: for (int i = -1; i <= 1; i++) { float x = i == 0 ? .35f : -.35f; d->AddLine(P(-1, i * .6f), P(1, i * .6f), q, w); d->AddCircleFilled(P(x, i * .6f), r * .26f, q); } break;
  case ICO_POWER: d->PathArcTo(c, r * .8f, -.95f, 4.09f, 24); d->PathStroke(q, 0, w * 1.15f); d->AddLine(P(0, -1), P(0, -.15f), q, w * 1.15f); break;
  case ICO_RESET: d->PathArcTo(c, r * .75f, -.6f, 4.3f, 24); d->PathStroke(q, 0, w * 1.15f); d->AddTriangleFilled(P(.25f, -.62f), P(.98f, -.72f), P(.72f, -.02f), q); break;
  case ICO_MORE: for (int i = -1; i <= 1; i++) d->AddCircleFilled(P(i * .6f, 0), r * .17f, q); break;
  case ICO_X: d->AddLine(P(-.6f, -.6f), P(.6f, .6f), q, w * 1.2f); d->AddLine(P(-.6f, .6f), P(.6f, -.6f), q, w * 1.2f); break;
  }
}
static bool iconButton(const char *id, int k, ImVec2 z, ImU32 bg, ImU32 fg) {
  ImVec2 p = ImGui::GetCursorScreenPos(); bool r = ImGui::InvisibleButton(id, z); auto d = ImGui::GetWindowDrawList();
  if (bg) d->AddRectFilled(p, {p.x + z.x, p.y + z.y}, ImGui::IsItemActive() ? IM_COL32(52, 64, 145, 255) : bg, 10);
  icon(d, k, {p.x + z.x / 2, p.y + z.y / 2}, std::min(z.x, z.y) * .26f, fg); return r;
}

// ------------------------------------------------------------------- play

struct Cluster { int kind; int part; ImVec2 c, h; };            // a group of controls and the space it takes
enum { CL_PAD, CL_FACE, CL_JOY, CL_ENC, CL_POT };
static bool in(ImVec2 p, ImVec2 c, ImVec2 h) { return fabsf(p.x - c.x) <= h.x && fabsf(p.y - c.y) <= h.y; }

static void keycap(ImDrawList *d, ImVec2 c, ImVec2 h, float round, bool dn, bool wired, int dir, const char *t, ImFont *f, float fs) {
  float o = dn ? 0 : 4; d->AddRectFilled({c.x - h.x, c.y - h.y + 4}, {c.x + h.x, c.y + h.y + 4}, INK, round);
  d->AddRectFilled({c.x - h.x, c.y - h.y + 4 - o}, {c.x + h.x, c.y + h.y + 4 - o}, !wired ? SHELL_LO : dn ? KEY_DN : KEY, round);
  if (dir >= 0) { arrow(d, {c.x, c.y + 4 - o}, dir, std::min(h.x, h.y) * .42f, PAPER); return; }
  ImVec2 m = f->CalcTextSizeA(fs, 1e9f, 0, t); if (m.x > h.x * 2 - 8) { fs *= (h.x * 2 - 8) / m.x; m = f->CalcTextSizeA(fs, 1e9f, 0, t); }
  d->AddText(f, fs, {c.x - m.x / 2, c.y - m.y / 2 + 4 - o}, PAPER, t);
}

static void glass(int n, ImVec2 c, ImVec2 box, ImFont *body, bool free) {   // one of the screens, as large as fits in the box
  Part *sc = find(n ? P_OLED : P_LCD); if (!sc) return; bool run = g_emu.running; auto d = ImGui::GetWindowDrawList(); float px = ImGui::GetIO().DisplayFramebufferScale.x;
  int nw = n ? 128 : sc->v["width"], nh = n ? sc->type == P_OLED91 ? 32 : 64 : sc->v["height"]; if (sc->v["turn"] & 1) std::swap(nw, nh);
  const float m = 9; float k = std::min((box.x - 2 * m) / nw, (box.y - 2 * m) / nh); if (k * px >= 2) k = std::floor(k * px) / px;
  ImVec2 h = {nw * k / 2, nh * k / 2}; c = {std::floor(c.x), std::floor(c.y)};
  d->AddRectFilled({c.x - h.x - m, c.y - h.y - m}, {c.x + h.x + m, c.y + h.y + m}, INK, 11); d->AddRectFilled({c.x - h.x, c.y - h.y}, {c.x + h.x, c.y + h.y}, IM_COL32(8, 9, 11, 255));
  int bl; { std::lock_guard<std::mutex> l(g_emu.m); bl = n ? g_emu.bright[1] : litBy(g_emu.bright[0]); }
  if (run && g_scr[n].tex && g_scr[n].w && bl > 0) { int g = (int)(255 * std::pow(bl / 255.f, .55f)); d->AddImage((ImTextureID)(intptr_t)g_scr[n].tex, {c.x - h.x, c.y - h.y}, {c.x + h.x, c.y + h.y}, {0, 0}, {1, 1}, IM_COL32(g, g, g, 255)); }
  else { const char *t = !run ? g_held ? "In reset" : "Powered off" : n ? "Not started" : "Backlight is off"; float fs = std::min(15.f, h.x / 4); ImVec2 q = body->CalcTextSizeA(fs, 1e9f, 0, t); d->AddText(body, fs, {c.x - q.x / 2, c.y - q.y / 2}, IM_COL32(150, 152, 158, 255), t); }
  if (!n && run && screenInfo(sc->type).touch) {                // a touch screen feels the finger that started on it
    static bool was = false; static ImVec2 uv; bool dn = false;
    for (auto &[id, f] : g_fing) { if (!f.owner && free && in(f.from, c, h)) f.owner = 100; if (f.owner == 100) { float X = std::clamp((f.at.x - c.x) / (2 * h.x) + .5f, 0.f, 1.f), Y = std::clamp((f.at.y - c.y) / (2 * h.y) + .5f, 0.f, 1.f); int q = sc->v["turn"] & 3; uv = q == 0 ? ImVec2(X, Y) : q == 1 ? ImVec2(1 - Y, X) : q == 2 ? ImVec2(1 - X, 1 - Y) : ImVec2(Y, 1 - X); dn = true; } }
    if (dn || was) g_emu.touch(dn, uv.x, uv.y);
    was = dn;
  }
}
static void screens(ImVec2 o, ImVec2 z, ImFont *body, bool free) {
  bool a = find(P_LCD), b = find(P_OLED); ImVec2 c = {o.x + z.x / 2, o.y + z.y / 2};
  if (a && b && z.x > z.y * 1.9f) { glass(0, {o.x + z.x * .31f, c.y}, {z.x * .6f, z.y}, body, free); glass(1, {o.x + z.x * .81f, c.y}, {z.x * .36f, z.y}, body, free); }
  else if (a && b) { glass(0, {c.x, o.y + z.y * .3f}, {z.x, z.y * .58f}, body, free); glass(1, {c.x, o.y + z.y * .81f}, {z.x, z.y * .38f}, body, free); }
  else if (a || b) glass(b, c, z, body, free);
  else { const char *t = "No screen on the bench"; ImVec2 q = body->CalcTextSizeA(15, 1e9f, 0, t); ImGui::GetWindowDrawList()->AddText(body, 15, {c.x - q.x / 2, c.y - q.y / 2}, INK, t); }
}

static void playPage(ImVec2 o, ImVec2 z, bool wide, ImFont *body, ImFont *big, SDL_Window *win) {
  auto d = ImGui::GetWindowDrawList(); auto &P = g_p.parts; bool run = g_emu.running, free = !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) && !g_sheet && !g_remote;
  d->AddRectFilled(o, {o.x + z.x, o.y + z.y}, SHELL_LO, 26); d->AddRectFilled(o, {o.x + z.x, o.y + z.y - 7}, SHELL, 26);
  o.x += 12; o.y += 12; z.x -= 24; z.y -= 31;
  // Sort the controls into groups
  auto btn = [&](const char *n) { for (size_t i = 0; i < P.size(); i++) if (P[i].type == P_BUTTON && !SDL_strcasecmp(P[i].name.c_str(), n)) return (int)i; return -1; };
  int dp[4] = {btn("UP"), btn("DOWN"), btn("LEFT"), btn("RIGHT")}, fc[4] = {btn("A"), btn("B"), btn("X"), btn("Y")}; bool pad = dp[0] >= 0 && dp[1] >= 0 && dp[2] >= 0 && dp[3] >= 0, face = fc[0] >= 0 && fc[1] >= 0;
  std::vector<int> rest; std::vector<Cluster> cl; if (pad) cl.push_back({CL_PAD, -1, {}, {}}); if (face) cl.push_back({CL_FACE, -1, {}, {}});
  for (size_t i = 0; i < P.size(); i++) {
    auto &p = P[i]; p.mouse = false;
    if (p.type == P_JOY) cl.push_back({CL_JOY, (int)i, {}, {}}); if (p.type == P_ENC) cl.push_back({CL_ENC, (int)i, {}, {}}); if (p.type == P_POT) cl.push_back({CL_POT, (int)i, {}, {}});
    if (p.type == P_BUTTON) { bool used = false; for (int k = 0; k < 4; k++) used |= (pad && dp[k] == (int)i) || (face && fc[k] == (int)i); if (!used) rest.push_back((int)i); }
  }
  const bool ir = find(P_IRRX); if (ir && !wide) z.y -= 46;

  // Give everything a place
  struct Key { int part; ImVec2 c, h; float round; int dir; }; std::vector<Key> keys; auto dirOf = [&](int i) { static const char *a[4] = {"UP", "DOWN", "LEFT", "RIGHT"}; for (int k = 0; k < 4; k++) if (!SDL_strcasecmp(P[i].name.c_str(), a[k])) return k; return -1; };
  ImVec2 so = o, sz = z;
  auto stack = [&](std::vector<Cluster *> v, float x, float w) { float n = 0; for (auto c : v) n += c->kind == CL_POT ? .45f : 1; if (n <= 0) return; float u = std::min(z.y / n, w * 1.12f), y = o.y + z.y / 2 - u * n / 2; for (auto c : v) { float h = u * (c->kind == CL_POT ? .45f : 1); c->c = {x + w / 2, y + h / 2}; c->h = {w / 2, h / 2}; y += h; } };
  if (wide) {
    std::vector<Cluster *> L, R; for (auto &c : cl) (c.kind == CL_PAD ? L : c.kind == CL_FACE ? R : L.size() <= R.size() ? L : R).push_back(&c);
    bool split = cl.empty() && rest.size() <= 4; float w = std::clamp(z.x * .25f, 130.f, 190.f); bool l = !L.empty() || (split && !rest.empty()), r = !R.empty() || (split && rest.size() > 1);
    stack(L, o.x, w); stack(R, o.x + z.x - w, w); so.x += l ? w + 6 : 0; sz.x -= (l ? w + 6 : 0) + (r ? w + 6 : 0);
    if (split) {                                                // few buttons: under the thumbs
      std::vector<int> a, b; for (int i : rest) { auto &n = P[i].name; bool back = !SDL_strcasecmp(n.c_str(), "LEFT") || !SDL_strcasecmp(n.c_str(), "UP") || !SDL_strcasecmp(n.c_str(), "BACK") || !SDL_strcasecmp(n.c_str(), "PREV") || !SDL_strcasecmp(n.c_str(), "DOWN"); (back ? a : b).push_back(i); }
      if (a.empty() && !b.empty()) { a.push_back(b[0]); b.erase(b.begin()); }
      if (b.empty() && a.size() > 1) { b.push_back(a.back()); a.pop_back(); }
      for (auto *v : {&a, &b}) for (size_t k = 0; k < v->size(); k++) { float q = std::min(w * .36f, z.y / v->size() * .42f); keys.push_back({(*v)[k], {v == &a ? o.x + w / 2 : o.x + z.x - w / 2, o.y + z.y * (k + .5f) / v->size()}, {q, q}, q, dirOf((*v)[k])}); }
    } else if (!rest.empty()) {
      int per = std::min<int>(rest.size(), 4), rows = (rest.size() + per - 1) / per; float h = 40, bw = std::min(110.f, sz.x / per - 8); sz.y -= rows * (h + 10);
      for (size_t k = 0; k < rest.size(); k++) { int rw = k / per, in = std::min<int>(per, rest.size() - rw * per); keys.push_back({rest[k], {so.x + sz.x / 2 + ((int)k % per - (in - 1) / 2.f) * (bw + 8), so.y + sz.y + 10 + rw * (h + 10) + h / 2}, {bw / 2, h / 2}, h / 2, dirOf(rest[k])}); }
    }
  } else {
    bool only = cl.empty() && rest.size() <= 3; int per = only ? std::max<int>(1, rest.size()) : cl.empty() ? 3 : std::min<int>(rest.size(), 4), rows = rest.empty() ? 0 : (rest.size() + per - 1) / per;
    float bw = std::min(only ? 108.f : 130.f, z.x / std::max(1, per) - 10), bh = only || cl.empty() ? bw * (only ? 1 : .62f) : 44, below = rows * (bh + 12);
    int pots = 0; for (auto &c : cl) pots += c.kind == CL_POT; int full = (int)cl.size() - pots, crow = (full + 1) / 2; float q = std::min(z.x / 2, 172.f); if (crow) q = std::min(q, (z.y * .6f - below - pots * 58) / crow); q = std::max(q, 96.f); below += crow * q + pots * 58;
    sz.y = z.y - below - 8; float y = o.y + sz.y + 12; int k = 0;
    for (auto &c : cl) if (c.kind != CL_POT) { bool lone = full % 2 && k == full - 1; bool right = c.kind == CL_FACE && !pad ? true : k & 1; c.c = {lone && c.kind != CL_FACE ? o.x + z.x / 2 : o.x + (right || (lone && c.kind == CL_FACE) ? z.x - q / 2 - 2 : q / 2 + 2), y + (k / 2) * q + q / 2}; c.h = {q / 2, q / 2}; k++; }
    y += crow * q; for (auto &c : cl) if (c.kind == CL_POT) { c.c = {o.x + z.x / 2, y + 29}; c.h = {z.x / 2, 27}; y += 58; }
    for (size_t i = 0; i < rest.size(); i++) { int rw = i / per, in = std::min<int>(per, rest.size() - rw * per); keys.push_back({rest[i], {o.x + z.x / 2 + ((int)i % per - (in - 1) / 2.f) * (bw + 10), y + 4 + rw * (bh + 12) + bh / 2}, {bw / 2, bh / 2}, std::min(bw, bh) / 2, dirOf(rest[i])}); }
  }

  if (ir) { if (wide) sz.y -= 46; ImGui::SetCursorScreenPos({so.x + sz.x / 2 - 75, (wide ? so.y + sz.y : o.y + z.y) + 8}); if (ImGui::Button("Remote control", {150, 38})) { if (run) g_remote = true; else say("Power on first."); } }
  screens(so, sz, body, free);
  if (g_bin.empty()) {
    ImVec2 c = {so.x + sz.x / 2, so.y + sz.y / 2}; ImGui::SetCursorScreenPos({c.x - 84, c.y - 50}); ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(110, 80, 245, 255)); if (ImGui::Button("Open .bin", {168, 44})) pickBin(win); ImGui::PopStyleColor();
    ImGui::SetCursorScreenPos({c.x - 84, c.y + 4}); if (ImGui::Button("Try the demo", {168, 44})) openDemo();
  }

  // Which finger works what. A finger stays with the group it came down on, and can slide between its buttons
  int id = 1; static std::set<int> was; std::set<int> now; double t = ImGui::GetTime();
  auto claim = [&](int id, ImVec2 c, ImVec2 h) { for (auto &[k, f] : g_fing) if (!f.owner && free && in(f.from, c, h)) f.owner = id; };
  auto press = [&](int i) { if (i >= 0) { P[i].mouse = true; now.insert(P[i].uid); } };
  for (auto &c : cl) {
    id++; float R = std::min(c.h.x, c.h.y); claim(id, c.c, c.h);
    if (c.kind == CL_PAD) {
      bool dn[4] = {}; for (auto &[k, f] : g_fing) if (f.owner == id) { ImVec2 v = {f.at.x - c.c.x, f.at.y - c.c.y}; float l = hypotf(v.x, v.y); if (l > R * .16f) { v.x /= l; v.y /= l; dn[0] |= v.y < -.4f; dn[1] |= v.y > .4f; dn[2] |= v.x < -.4f; dn[3] |= v.x > .4f; } }
      float a = R * .33f, g = R * .62f; const ImVec2 off[4] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}}; d->AddRectFilled({c.c.x - a, c.c.y - a}, {c.c.x + a, c.c.y + a + 4}, INK, 4);
      for (int k = 0; k < 4; k++) { if (dn[k]) press(dp[k]); keycap(d, {c.c.x + off[k].x * g, c.c.y + off[k].y * g}, {a - 1, a - 1}, 9, P[dp[k]].down(), P[dp[k]].pin[0] >= 0, k, "", big, 20); }
    } else if (c.kind == CL_FACE) {
      const ImVec2 off[4] = {{1, 0}, {0, 1}, {0, -1}, {-1, 0}}; bool two = fc[2] < 0 && fc[3] < 0; float g = R * .6f, a = R * (two ? .42f : .33f);   // A right, B bottom, X top, Y left; only A and B: on a slant
      auto at = [&](int k) { return two ? ImVec2(c.c.x + (k ? -1 : 1) * R * .5f, c.c.y + (k ? 1 : -1) * R * .28f) : ImVec2(c.c.x + off[k].x * g, c.c.y + off[k].y * g); };
      for (auto &[k, f] : g_fing) if (f.owner == id) { int best = -1, next = -1; float e = 1e9f, e2 = 1e9f; for (int j = 0; j < 4; j++) if (fc[j] >= 0) { float q = hypotf(f.at.x - at(j).x, f.at.y - at(j).y); if (q < e) { e2 = e; next = best; e = q; best = j; } else if (q < e2) { e2 = q; next = j; } } if (best >= 0 && e < a * 2) { press(fc[best]); if (next >= 0 && e2 < a * 1.18f && e > a * .75f) press(fc[next]); } }   // between two of them: both
      for (int k = 0; k < 4; k++) if (fc[k] >= 0) keycap(d, at(k), {a, a}, a, P[fc[k]].down(), P[fc[k]].pin[0] >= 0, -1, P[fc[k]].name.c_str(), big, a * .9f);
    } else if (c.kind == CL_JOY) {
      auto &p = P[c.part]; float a = R * .82f, m = a * .55f; ImVec2 v = {}; bool on = false; for (auto &[k, f] : g_fing) if (f.owner == id) { v = {(f.at.x - c.c.x) / m, (f.at.y - c.c.y) / m}; on = true; static std::map<int, Uint32> tap; if (f.at.x == f.from.x && SDL_GetTicks() - f.since < 40) { if (f.since - tap[p.uid] < 350) p.sw = true; tap[p.uid] = f.since; } }   // tap twice and hold: press the stick
      float l = std::max(1.f, hypotf(v.x, v.y)); p.jx = v.x / l; p.jy = v.y / l; if (!on) p.sw = false;
      d->AddCircleFilled(c.c, a, SHELL_LO, 48); d->AddCircle(c.c, a, INK, 48, 3); ImVec2 q = {c.c.x + p.jx * m, c.c.y + p.jy * m}; d->AddCircleFilled({q.x, q.y + 4}, a * .52f, INK, 40); d->AddCircleFilled(q, a * .52f, p.sw ? KEY_DN : KEY, 40); d->AddCircle(q, a * .34f, IM_COL32(82, 86, 93, 255), 40, 2);
    } else if (c.kind == CL_ENC) {
      auto &p = P[c.part]; float a = R * .82f; int turn = 0; p.sw = false; static double next = 0; bool any = false;
      for (auto &[k, f] : g_fing) if (f.owner == id) { float x = f.at.x - c.c.x, l = hypotf(x, f.at.y - c.c.y); if (l < a * .42f) p.sw = true; else { any = true; if (t >= next) { bool first = next == 0; turn = x > 0 ? 1 : -1; next = t + (first ? .35 : .09); } } }
      if (!any) next = 0;
      if (turn && run && p.pin[0] >= 0 && p.pin[1] >= 0 && p.pin[0] < 49 && p.pin[1] < 49) { p.turned += turn; int8_t b[4] = {'E', (int8_t)p.pin[0], (int8_t)p.pin[1], (int8_t)turn}; g_emu.tell(b, 4); platHaptic(); }
      d->AddCircleFilled({c.c.x, c.c.y + 4}, a, INK, 48); d->AddCircleFilled(c.c, a, KEY, 48); d->AddCircleFilled(c.c, a * .42f, p.sw ? KEY_DN : IM_COL32(82, 86, 93, 255), 40); arrow(d, {c.c.x - a * .7f, c.c.y}, 2, a * .17f, PAPER); arrow(d, {c.c.x + a * .7f, c.c.y}, 3, a * .17f, PAPER);
      float r = p.turned * .314f; d->AddCircleFilled({c.c.x + sinf(r) * a * .28f, c.c.y - cosf(r) * a * .28f}, a * .07f, PAPER);
    } else {
      auto &p = P[c.part]; float x0 = c.c.x - c.h.x + 26, x1 = c.c.x + c.h.x - 26; for (auto &[k, f] : g_fing) if (f.owner == id) p.v["level"] = (int)(std::clamp((f.at.x - x0) / (x1 - x0), 0.f, 1.f) * 1000);
      float x = x0 + (x1 - x0) * p.v["level"] / 1000.f; d->AddLine({x0, c.c.y}, {x1, c.c.y}, INK, 8); d->AddLine({x0, c.c.y}, {x, c.c.y}, KEY_DN, 8); d->AddCircleFilled({x, c.c.y + 3}, 19, INK, 32); d->AddCircleFilled({x, c.c.y}, 19, KEY, 32);
    }
  }
  id++; for (auto &k : keys) claim(id, k.c, {k.h.x + 8, k.h.y + 8});
  for (auto &[q, f] : g_fing) if (f.owner == id) for (auto &k : keys) if (in(f.at, k.c, {k.h.x + 5, k.h.y + 5})) press(k.part);
  for (auto &k : keys) keycap(d, k.c, k.h, k.round, P[k.part].down(), P[k.part].pin[0] >= 0, k.dir, P[k.part].name.c_str(), big, std::min(k.h.y * .75f, 20.f));
  for (int u : now) if (!was.count(u)) { platHaptic(); break; }
  was = now;
  for (auto &[k, f] : g_fing) if (!f.owner) f.owner = -1;
}

// ------------------------------------------------------------------ bench

static void benchPage(ImVec2 o, ImVec2 z, bool wide, ImFont *ui, ImFont *big) {
  auto &io = ImGui::GetIO(); auto &P = g_p.parts;
  const float bar = 50; bool one = g_sel.size() == 1 && *g_sel.begin() < (int)P.size(), sheet = one; float sh = sheet ? wide ? 290.f : std::min(300.f, z.y * .48f) : 0; ImVec2 a = {z.x - (wide ? sh : 0), z.y - bar - (wide ? 0 : sh)};
  static int seen = -2; int sel = one ? *g_sel.begin() : -2; if (sel != seen && sel > -2 && g_cam.z > 0 && g_drag.kind == D_NONE) {   // keep what was tapped in view when the sheet opens
    Box b = sel < 0 ? bodyB() : body(P[sel]); ImVec2 c = {(b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2}; float w = a.x / g_cam.z / 2, h = a.y / g_cam.z / 2; if (fabsf(c.x - g_cam.cx) > w * .7f) g_cam.cx = c.x; if (fabsf(c.y - g_cam.cy) > h * .7f) g_cam.cy = c.y; }
  if (g_drag.kind == D_NONE) seen = sel;

  // Two fingers: zoom and move. On a PC the mouse wheel does it
  static bool pinch = false; static float d0; static ImVec2 m0; int n = 0; ImVec2 f[2]; for (auto &[k, q] : g_fing) if (n < 2 && in(q.from, {o.x + a.x / 2, o.y + a.y / 2}, {a.x / 2, a.y / 2})) f[n++] = q.at;
  g_noHand = false;
  if (n == 2 && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
    float d = std::max(20.f, hypotf(f[0].x - f[1].x, f[0].y - f[1].y)); ImVec2 m = {(f[0].x + f[1].x) / 2, (f[0].y + f[1].y) / 2};
    if (pinch && g_cam.z > 0) { float s = g_cam.z, q = std::clamp(s * d / d0, .8f, 60.f); ImVec2 w = {(m0.x - o.x - a.x / 2) / s + g_cam.cx, (m0.y - o.y - a.y / 2) / s + g_cam.cy}; g_cam.z = q; g_cam.cx = w.x - (m.x - o.x - a.x / 2) / q; g_cam.cy = w.y - (m.y - o.y - a.y / 2) / q; g_moved = true; }
    if (!pinch && g_drag.kind) g_cancel = true;
    pinch = true; d0 = d; m0 = m; g_noHand = true;
  } else if (pinch) { if (g_fing.empty()) pinch = false; g_noHand = true; }
  // Holding still is the right mouse button
  static bool done = false; if (g_fing.size() != 1) done = false;
  else { auto &q = g_fing.begin()->second; if (!done && !pinch && SDL_GetTicks() - q.since > 450 && hypotf(q.at.x - q.from.x, q.at.y - q.from.y) < 8 && in(q.from, {o.x + a.x / 2, o.y + a.y / 2}, {a.x / 2, a.y / 2}) && (g_drag.kind == D_NONE || !(g_drag.kind == D_PRESS || g_drag.kind == D_TOUCH || g_drag.kind == D_KNOB))) { done = true; g_long = true; platHaptic(); } }

  drawBench(o, a, ui, big); g_long = g_cancel = false;

  ImGui::SetCursorScreenPos({o.x, o.y + a.y + 6}); ImGui::BeginChild("tools", {a.x, bar - 6}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  float w = (a.x - 4 * 6) / 5, h = bar - 10; ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {2, 6}); bool add = false;
  if (ImGui::Button("Add", {w, h})) add = true; ImGui::SameLine(0, 6); if (ImGui::Button("Tidy", {w, h})) tidyUp(); ImGui::SameLine(0, 6);
  ImGui::BeginDisabled(g_undo.empty()); if (ImGui::Button("Undo", {w, h})) { restore(g_undo, g_redo, "undo"); g_sel.clear(); } ImGui::EndDisabled(); ImGui::SameLine(0, 6);
  if (ImGui::Button("Fit", {w, h})) fitView(); ImGui::SameLine(0, 6); if (ImGui::Button("Picture", {w, h})) g_picture = true;
  ImGui::PopStyleVar(); ImGui::EndChild();
  if (add) ImGui::OpenPopup("addpart");
  float aw = std::min(io.DisplaySize.x - 16 - g_safe[0] - g_safe[2], 300.f); ImGui::SetNextWindowPos({g_safe[0] + (io.DisplaySize.x - g_safe[0] - g_safe[2] - aw) / 2, g_safe[1] + 8}); ImGui::SetNextWindowSize({aw, io.DisplaySize.y - g_safe[1] - g_safe[3] - 16});
  if (ImGui::BeginPopup("addpart")) { if (addMenu({}, false)) ImGui::CloseCurrentPopup(); ImGui::EndPopup(); }

  if (sheet && !g_sel.empty()) {
    ImVec2 p = wide ? ImVec2(o.x + a.x + 8, o.y) : ImVec2(o.x, o.y + a.y + bar + 2), q = wide ? ImVec2(sh - 8, z.y) : ImVec2(z.x, sh - 2); ImGui::SetCursorScreenPos(p); ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(18, 25, 64, 255));
    ImGui::BeginChild("part", q, ImGuiChildFlags_AlwaysUseWindowPadding); ImGui::PopStyleColor();
    ImVec2 at = ImGui::GetCursorScreenPos(); float right = at.x + ImGui::GetContentRegionAvail().x; bool close = false;
    if (sel < 0) { ImGui::TextUnformatted(g_p.b().title); ImGui::Spacing(); ImGui::TextWrapped("Drag it to move it. Pinch to zoom in on the pins, then drag from a pin to a part."); if (ImGui::Button("Rotate")) rotateSelected(); }
    else { ImGui::PushFont(big); ImGui::TextUnformatted(P[sel].type == P_BUTTON ? (P[sel].name + " button").c_str() : P[sel].t().single ? P[sel].t().title : nameOf(P[sel]).c_str()); ImGui::PopFont(); ImGui::Dummy({1, 2}); settings(true); }
    ImGui::SetCursorScreenPos({right - 34, at.y - 8}); if (iconButton("close", ICO_X, {38, 34}, IM_COL32(29, 38, 96, 255), IM_COL32(214, 218, 240, 255))) close = true;
    ImGui::EndChild(); if (close) g_sel.clear();
  }
}

// --------------------------------------------------------------- the rest

static void projectSheet(ImFont *big, SDL_Window *win) {
  auto &io = ImGui::GetIO(); static bool open = false; if (g_sheet && !open) { ImGui::OpenPopup("projects"); open = true; }
  float w = std::min(io.DisplaySize.x - g_safe[0] - g_safe[2] - 16, 420.f), h = io.DisplaySize.y - g_safe[1] - g_safe[3] - 16;
  ImGui::SetNextWindowPos({g_safe[0] + 8, g_safe[1] + 8}); ImGui::SetNextWindowSizeConstraints({w, 100}, {w, h});
  if (ImGui::BeginPopup("projects", ImGuiWindowFlags_AlwaysAutoResize)) {
    bool shut = false; ImGui::PushFont(big); ImGui::TextUnformatted("Projects"); ImGui::PopFont();
    for (int i = 0; i < (int)g_list.size(); i++) {
      ImGui::PushID(i); bool cur = i == g_cur; ImGui::PushStyleColor(ImGuiCol_Button, cur ? KEY_DN : IM_COL32(18, 25, 64, 255)); ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0, .5f});
      if (ImGui::Button(((cur ? g_p.name : g_list[i].name) + "\n" + BOARD[g_list[i].board].title).c_str(), {w - 32 - 52, 54})) { if (!cur) g_want = i; shut = true; }
      ImGui::PopStyleVar(); ImGui::PopStyleColor(); ImGui::SameLine(0, 6); if (iconButton("more", ICO_MORE, {46, 54}, IM_COL32(18, 25, 64, 255), IM_COL32(214, 218, 240, 255))) ImGui::OpenPopup("pm");
      if (ImGui::BeginPopup("pm")) {
        if (ImGui::MenuItem("Rename")) { g_rename = i; shut = true; }
        if (ImGui::MenuItem("Duplicate")) { if (cur) saveProject(); Bytes b; Project q; readFile(g_list[i].dir / "project.ini", b); unpack(std::string(b.begin(), b.end()), q); q.name += " copy"; q.bin.clear(); g_want = store(q); shut = true; }
        if (ImGui::MenuItem("Delete")) { g_delete = i; shut = true; }
        ImGui::EndPopup();
      }
      ImGui::PopID();
    }
    ImGui::Separator(); float hw = (w - 32 - 8) / 2;
    if (ImGui::Button("New project", {hw, 44})) { g_newOpen = true; shut = true; } ImGui::SameLine(); if (ImGui::Button("Try the demo", {hw, 44})) { openDemo(); shut = true; }
    if (shut) { ImGui::CloseCurrentPopup(); g_sheet = false; }
    ImGui::EndPopup();
  } else if (open) { open = false; g_sheet = false; }
  (void)win;
}

template <class S> static void phoneFrame(SDL_Window *win, ImFont *ui, ImFont *big, ImFont *mono, S serial, std::string &cn, size_t &ln, bool &unread) {
  auto &io = ImGui::GetIO(); platSafe(win, g_safe); fingerScroll(); auto d = ImGui::GetWindowDrawList(); bool wide = io.DisplaySize.x > io.DisplaySize.y, on = g_emu.running;
  const float rail = wide ? 60 : 0, bar = wide ? 0 : 54, head = wide ? 40 : 46; ImVec2 o = {g_safe[0] + rail + (wide ? 6 : 8), g_safe[1] + (wide ? 6 : 2)}, z = {io.DisplaySize.x - g_safe[2] - (wide ? 6 : 8) - o.x, io.DisplaySize.y - g_safe[3] - bar - o.y};
  if (wide) z.y = io.DisplaySize.y - std::max(6.f, g_safe[3] - 8) - o.y;
  if (g_showSettings) { g_showSettings = false; if (g_page != 1) g_page = 4; }

  // Top row: which project, open, power
  const ImU32 btn = IM_COL32(29, 38, 96, 255), txt = IM_COL32(242, 243, 250, 255); float bh = head - 6, x = o.x, r = o.x + z.x; auto dr = ImGui::GetWindowDrawList();
  if (auto t = texOf(A_MARK, 34 * io.DisplayFramebufferScale.x)) dr->AddImage(t, {x, o.y + bh / 2 - 16}, {x + 32, o.y + bh / 2 + 16});
  ImGui::SetCursorScreenPos({x, o.y}); if (ImGui::InvisibleButton("site", {34, bh})) platWeb(SITE); x += 40;
  float rw = bh * 1.12f; r -= rw; ImGui::SetCursorScreenPos({r, o.y}); if (iconButton("pwr", ICO_POWER, {rw, bh}, on ? KEY_DN : btn, txt)) { if (on) powerOff(); else powerOn(); } r -= 6;
  if (on) { r -= rw; ImGui::SetCursorScreenPos({r, o.y}); if (iconButton("rst", ICO_RESET, {rw, bh}, btn, txt)) powerOn(); r -= 6; }
  float ow = ImGui::CalcTextSize("Open .bin").x + 20; r -= ow; dr->AddRectFilled({r, o.y + 3}, {r + ow, o.y + bh + 3}, KEY_DN, 10);
  ImGui::PushStyleColor(ImGuiCol_Button, txt); ImGui::PushStyleColor(ImGuiCol_ButtonHovered, txt); ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(201, 190, 255, 255)); ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(10, 14, 39, 255));
  ImGui::SetCursorScreenPos({r, o.y}); if (ImGui::Button("Open .bin", {ow, bh})) pickBin(win); ImGui::PopStyleColor(4); r -= 8;
  { ImVec2 a = {x, o.y}, e = {r, o.y + bh}; ImGui::SetCursorScreenPos(a); if (ImGui::InvisibleButton("proj", {std::max(20.f, e.x - a.x), bh})) g_sheet = true; dr->AddRectFilled(a, e, ImGui::IsItemActive() ? btn : IM_COL32(18, 25, 64, 255), 10); dr->PushClipRect(a, {e.x - 20, e.y}, true); dr->AddText(ui, 16, {a.x + 10, a.y + bh / 2 - 8}, txt, g_p.name.c_str()); dr->PopClipRect(); arrow(dr, {e.x - 13, a.y + bh / 2}, 1, 4.5f, IM_COL32(172, 179, 216, 255)); }
  o.y += head; z.y -= head;

  // Tabs: along the bottom, or down the side
  static const char *names[5] = {"Play", "Bench", "Serial", "Pins", "Settings"}; int before = g_page;
  for (int i = 0; i < 5; i++) {
    float w = io.DisplaySize.x / 5, h = std::min(58.f, (io.DisplaySize.y - g_safe[1] - 12) / 5); ImVec2 p = wide ? ImVec2(g_safe[0], g_safe[1] + 6 + i * h) : ImVec2(i * w, io.DisplaySize.y - g_safe[3] - bar + 4), q = wide ? ImVec2(rail, h) : ImVec2(w, bar);
    ImGui::PushID(i); ImGui::SetCursorScreenPos(p); if (ImGui::InvisibleButton("tab", q)) g_page = i; ImGui::PopID(); ImU32 c = g_page == i ? IM_COL32(201, 190, 255, 255) : IM_COL32(140, 148, 190, 255); ImVec2 m = {p.x + q.x / 2, p.y + q.y / 2 - 8};
    if (g_page == i) d->AddRectFilled({m.x - 24, m.y - 14}, {m.x + 24, m.y + 14}, IM_COL32(29, 38, 96, 255), 14);
    icon(d, i, m, 10, c); ImVec2 t = ui->CalcTextSizeA(11.5f, 1e9f, 0, names[i]); d->AddText(ui, 11.5f, {m.x - t.x / 2, m.y + 14}, c, names[i]); if (i == 3 && unread) d->AddCircleFilled({m.x + 14, m.y - 9}, 4, IM_COL32(255, 128, 107, 255));
  }
  if (g_page != before) { for (auto &p : g_p.parts) p.mouse = false; g_sel.clear(); saveProject(); }

  ImGui::SetCursorScreenPos(o);
  if (g_page == 0) { updateRoutes(false); playPage(o, z, wide, ui, big, win); }
  else if (g_page == 1) benchPage(o, z, wide, ui, big);
  else {
    ImGui::BeginChild("page", z);
    if (g_page == 2) serial();
    if (g_page == 3 && ImGui::BeginTabBar("sub")) {
      if (ImGui::BeginTabItem("Pins")) { pinTable(); ImGui::EndTabItem(); }
      if (ImGui::BeginTabItem(unread ? "Checks *###w" : "Checks###w")) { unread = false; wiringTab(cn, ln, mono); ImGui::EndTabItem(); }
      if (ImGui::BeginTabItem("Signals")) { drawSignals(ImGui::GetContentRegionAvail().y, mono); ImGui::EndTabItem(); }
      ImGui::EndTabBar();
    }
    if (g_page == 4) { g_sel.clear(); settings(false); }
    ImGui::EndChild();
  }

  // What just happened, for a few seconds; and the wiring that waits for a restart
  static std::string msg; static Uint32 since = 0; if (msg != g_msg) { msg = g_msg; since = SDL_GetTicks(); }
  float ty = o.y + 8; auto fd = ImGui::GetForegroundDrawList(); Uint32 show = g_msgBad ? 9000 : 2600 + (Uint32)msg.size() * 25;
  if (!msg.empty() && SDL_GetTicks() - since < show) { float w = std::min(z.x - 24, 380.f); ImVec2 t = ui->CalcTextSizeA(14, 1e9f, w - 24, msg.c_str()); float tx = o.x + (z.x - t.x - 24) / 2; fd->AddRectFilled({tx, ty}, {tx + t.x + 24, ty + t.y + 16}, g_msgBad ? IM_COL32(92, 28, 40, 245) : IM_COL32(23, 32, 80, 245), 12); fd->AddText(ui, 14, {tx + 12, ty + 8}, g_msgBad ? IM_COL32(255, 200, 185, 255) : txt, msg.c_str(), nullptr, w - 24); for (auto &[k, f] : g_fing) if (f.from.y < ty + t.y + 16 && f.from.y > ty && f.from.x > tx && f.from.x < tx + t.x + 24) since = SDL_GetTicks() - show; }
  if (g_dirty && g_page < 2 && !g_sheet) { float w = 170; ImGui::SetNextWindowPos({o.x + (z.x - w) / 2, o.y + (g_page ? z.y - 104 : 8)}); ImGui::SetNextWindowBgAlpha(0); if (g_page == 0 || g_sel.empty()) { ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0}); ImGui::Begin("apply", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing); ImGui::PushStyleColor(ImGuiCol_Button, KEY_DN); if (ImGui::Button("Apply and restart", {w, 40})) powerOn(); ImGui::PopStyleColor(); ImGui::End(); ImGui::PopStyleVar(); } }
  projectSheet(big, win);
}
