// Finds a tidy path for every wire on the bench: right angles, around the parts, one lane per wire.
// Routing runs on its own thread, so parts can be dragged while the wires rearrange.
#pragma once
#include <queue>
#include <condition_variable>
struct Term { ImVec2 p; int dir; };                              // dir: way out of the pad, 0 right, 1 left, 2 down, 3 up
struct Wire { int net; Term a, b; std::vector<ImVec2> pts; bool joined = false; int part = -1, pad = -1, hx = -1, to = -1; bool lost = false; std::vector<ImVec2> via = {}; };   // joined: ends on another wire of its net; hx: header pin; to: the resistor it ends at; via: points it has to pass

struct Router {
  static constexpr float hug = 4, crs = 25, trn = 12, knk = 14;   // what running beside a wire, crossing one, a corner, and a corner right after another cost, in cells
  static constexpr int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
  static constexpr float st = .635f;                             // a quarter of a header's pitch
  float ox, oy; int nx, ny; std::vector<uint8_t> blk, front; std::vector<int> oh, ov; std::vector<Wire> w;
  std::vector<float> g; std::vector<int> from, touched;           // touched: what the last search has to clean up
  Router(Box a) : ox(std::floor(a.x0 / st) * st), oy(std::floor(a.y0 / st) * st), nx((int)((a.x1 - ox) / st) + 2), ny((int)((a.y1 - oy) / st) + 2), blk(nx * ny), front(nx * ny), oh(nx * ny), ov(nx * ny) {}
  int cx(float x) const { return std::clamp((int)std::lround((x - ox) / st), 0, nx - 1); }
  int cy(float y) const { return std::clamp((int)std::lround((y - oy) / st), 0, ny - 1); }
  void block(const Box &b) {
    for (int y = std::max(0, (int)std::ceil((b.y0 - oy) / st)); y <= std::min(ny - 1, (int)std::floor((b.y1 - oy) / st)); y++) for (int x = std::max(0, (int)std::ceil((b.x0 - ox) / st)); x <= std::min(nx - 1, (int)std::floor((b.x1 - ox) / st)); x++) blk[y * nx + x] = 1;
  }
  int door(const Term &t) const {                                // first free cell in front of a pad
    int x = cx(t.p.x), y = cy(t.p.y);
    do { x += DX[t.dir]; y += DY[t.dir]; } while (x > 0 && y > 0 && x < nx - 1 && y < ny - 1 && blk[y * nx + x]);
    return std::clamp(y, 1, ny - 2) * nx + std::clamp(x, 1, nx - 2);
  }
  void keepClear(const Term &t) { int n = door(t); for (int k = 0; k < 3; k++) { int m = n + k * (DX[t.dir] + DY[t.dir] * nx); if (m >= 0 && m < nx * ny) front[m] = std::max<uint8_t>(front[m], (3 - k) | (t.dir < 2 ? 0 : 4)); } }
  void occupy() {
    std::fill(oh.begin(), oh.end(), 0); std::fill(ov.begin(), ov.end(), 0);
    for (auto &q : w) if (!q.lost) for (size_t i = 1; i < q.pts.size(); i++) {
      int x0 = cx(q.pts[i - 1].x), y0 = cy(q.pts[i - 1].y), x1 = cx(q.pts[i].x), y1 = cy(q.pts[i].y); bool h = y0 == y1;
      for (int x = std::min(x0, x1); x <= std::max(x0, x1); x++) for (int y = std::min(y0, y1); y <= std::max(y0, y1); y++) (h ? oh : ov)[y * nx + x] = q.net;
    }
  }
  int freeCell(ImVec2 p) const {                                // where a bend can be: the nearest cell that no part covers
    int x = std::clamp(cx(p.x), 1, nx - 2), y = std::clamp(cy(p.y), 1, ny - 2), best = -1; float bd = 1e9f;
    for (int r = 0; r < std::max(nx, ny) && best < 0; r++) for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) {
      if (std::max(abs(i), abs(j)) != r) continue;
      int X = x + i, Y = y + j; if (X < 1 || Y < 1 || X >= nx - 1 || Y >= ny - 1 || blk[Y * nx + X]) continue;
      float e = (float)(i * i + j * j); if (e < bd) { bd = e; best = Y * nx + X; }
    }
    return best;
  }
  // Goals: pads, or any cell already used by the same net when tree is set. Bends made by hand are passed on the way
  bool route(Wire &q, const std::vector<Term> &goals, bool tree) {
    int N = nx * ny; std::vector<int> gd; for (auto &t : goals) gd.push_back(door(t));
    auto same = [&](int n) { return tree && (oh[n] == q.net || ov[n] == q.net); };
    // How far it is at least: to the nearest pad, or to the box around what the net already covers
    int tx0 = nx, ty0 = ny, tx1 = -1, ty1 = -1;
    if (tree) for (auto &k : w) if (k.net == q.net && !k.lost && &k != &q) for (auto &p : k.pts) { tx0 = std::min(tx0, cx(p.x)); tx1 = std::max(tx1, cx(p.x)); ty0 = std::min(ty0, cy(p.y)); ty1 = std::max(ty1, cy(p.y)); }
    std::vector<uint8_t> mine; if (!q.via.empty()) mine.assign(N, 0);
    int pad = -1; std::vector<int> all;                        // states passed so far
    auto search = [&](int s, int via) {                        // via: a cell to reach, or -1 for the end of the wire
      if (g.size() != (size_t)N * 4) { g.assign(N * 4, 1e9f); from.assign(N * 4, -1); } else for (int c : touched) { g[c] = 1e9f; from[c] = -1; }
      touched.assign(1, s); int hit = -1;
      auto away = [&](int dx, int dy) { return (float)(dx + dy) + (dx && dy ? trn : 0); };   // not in line with the goal: at least one corner to come
      auto heur = [&](int n) { int x = n % nx, y = n / nx; if (via >= 0) return away(abs(x - via % nx), abs(y - via / nx)); float b = 1e6f; for (int k : gd) b = std::min(b, away(abs(x - k % nx), abs(y - k / nx))); if (tx1 >= 0) b = std::min(b, away(std::max({tx0 - x, x - tx1, 0}), std::max({ty0 - y, y - ty1, 0}))); return b; };
      using E = std::pair<float, int>; std::priority_queue<E, std::vector<E>, std::greater<E>> pq;
      g[s] = 0; pq.push({heur(s / 4), s});
      while (!pq.empty()) {
        auto [f, c] = pq.top(); pq.pop(); int n = c / 4, dir = c % 4; if (f > g[c] + heur(n) + .01f) continue;
        if (via >= 0) { if (n == via) hit = c; }
        else {
          for (size_t i = 0; i < gd.size(); i++) if (gd[i] == n && dir == (goals[i].dir ^ 1)) { hit = c; pad = (int)i; }
          if (hit < 0 && same(n)) hit = c;
        }
        if (hit >= 0) break;
        int x = n % nx, y = n / nx;
        for (int k = 0; k < 4; k++) {
          if (k == (dir ^ 1)) continue;
          int X = x + DX[k], Y = y + DY[k]; if (X < 1 || Y < 1 || X >= nx - 1 || Y >= ny - 1) continue;
          int m = Y * nx + X; if (blk[m]) continue;
          bool h = k < 2; auto &al = h ? oh : ov, &ac = h ? ov : oh; int o = h ? nx : 1; float cost = 1;
          auto other = [&](int v) { return v && v != q.net; };
          if (other(al[m])) cost += 300;                       // on top of another wire
          if (other(ac[m])) cost += crs;                       // crossing one
          if (other(al[m - o])) cost += hug;
          if (other(al[m + o])) cost += hug;                  // hugging one
          if (tree && (al[m - o] == q.net || al[m + o] == q.net)) cost += 8;   // beside its own net: better to join it
          if (!mine.empty() && mine[m] & (h ? 1 : 2)) cost += 40;   // back over itself
          if (front[m] && h == !!(front[m] & 4)) cost += 3 * (front[m] & 3);   // running past a pad
          if (k != dir) {
            for (int b = c, i = 0; i < 3 && from[b] >= 0; i++) { int a = from[b]; if (a % 4 != b % 4) { cost += knk; break; } b = a; }   // a little step right after another corner
            cost += trn + 2 * (front[n] & 3); if (other(oh[n]) || other(ov[n])) cost += 300; }
          int c2 = m * 4 + k; float ng = g[c] + cost;
          if (ng < g[c2]) { if (g[c2] > 9e8f) touched.push_back(c2); g[c2] = ng; from[c2] = c; pq.push({ng + heur(m), c2}); }
        }
      }
      return hit;
    };
    int at = door(q.a) * 4 + q.a.dir, hit = -1;
    auto keep = [&](int h) { std::vector<int> v; for (int c = h; c >= 0; c = from[c]) v.push_back(c); std::reverse(v.begin(), v.end()); all.insert(all.end(), v.begin() + (all.empty() ? 0 : 1), v.end()); if (!mine.empty()) for (int c : v) mine[c / 4] |= c % 4 < 2 ? 1 : 2; };
    for (auto &p : q.via) { int v = freeCell(p); if (v < 0 || v == at / 4) continue; if (int h = search(at, v); h >= 0) { keep(h); at = h; } }
    hit = search(at, -1); if (hit >= 0) keep(hit);
    q.pts.clear(); q.lost = hit < 0;
    if (hit < 0) { q.b = goals[0]; q.pts = {q.a.p, {q.b.p.x, q.a.p.y}, q.b.p}; q.joined = false; return false; }   // boxed in: a plain corner beats no wire
    std::vector<ImVec2> r; if (pad >= 0) { q.b = goals[pad]; q.hx = goals.size() > 1 ? pad : q.hx; r.push_back(q.b.p); } q.joined = pad < 0;
    for (size_t i = all.size(); i-- > 0;) if (int c = all[i]; c >= 0) r.push_back({ox + (c / 4 % nx) * st, oy + (c / 4 / nx) * st});
    r.push_back(q.a.p); std::reverse(r.begin(), r.end());
    // Pads can sit a little off the grid: slide the whole first and last run over to them
    auto slide = [&](int dir) { float ImVec2::*m = dir < 2 ? &ImVec2::y : &ImVec2::x; float v = r[1].*m; for (size_t i = 1; i + 1 < r.size() && fabsf(r[i].*m - v) < .01f; i++) r[i].*m = r[0].*m; };
    if (r.size() > 2) { slide(q.a.dir); if (pad >= 0) { std::reverse(r.begin(), r.end()); slide(q.b.dir); std::reverse(r.begin(), r.end()); } }
    else if (q.joined) (q.a.dir < 2 ? r[1].y : r[1].x) = q.a.dir < 2 ? r[0].y : r[0].x;   // straight onto the wire it meets
    for (auto &p : r) if (q.pts.size() > 1) { auto &a = q.pts[q.pts.size() - 2], &b = q.pts.back(); if ((fabsf(a.x - b.x) < .01f && fabsf(b.x - p.x) < .01f) || (fabsf(a.y - b.y) < .01f && fabsf(b.y - p.y) < .01f)) b = p; else q.pts.push_back(p); } else q.pts.push_back(p);
    return true;
  }
  static float len(const Wire &q) { return (q.via.empty() ? 0 : -1e6f) + fabsf(q.a.p.x - q.b.p.x) + 2 * fabsf(q.a.p.y - q.b.p.y); }
  // Wires bent by hand choose first, then short ones; then each one gets another chance with all the others in place
  void run(std::vector<Wire> sig, int passes) {
    std::map<int, int> n; for (auto &q : sig) if (q.net < 1000) n[q.net]++;   // a supply wire with a pin of its own goes all the way
    std::vector<Wire> bus; for (auto &q : sig) (q.net < 1000 && n[q.net] > 1 ? bus : w).push_back(q);
    std::sort(w.begin(), w.end(), [](auto &a, auto &b) { return len(a) < len(b); });
    for (auto &q : w) q.lost = true;
    for (auto &q : w) { route(q, {q.b}, false); occupy(); }
    for (int pass = 0; pass < passes; pass++) for (auto &q : w) { q.lost = true; occupy(); route(q, {q.b}, false); occupy(); }
    // Wires that share a pin meet on the way
    std::sort(bus.begin(), bus.end(), [](auto &a, auto &b) { return a.net != b.net ? a.net < b.net : len(a) < len(b); });
    for (auto &q : bus) { route(q, {q.b}, true); w.push_back(q); occupy(); }
  }
  void power(int net, std::vector<Wire> f, const std::vector<Term> &pins, const std::vector<int> &hx) {
    if (pins.empty()) return;
    auto l = [&](const Term &t) { float b = 1e9f; for (auto &p : pins) b = std::min(b, fabsf(t.p.x - p.p.x) + fabsf(t.p.y - p.p.y)); return b; };
    std::sort(f.begin(), f.end(), [&](auto &a, auto &b) { return a.via.empty() != b.via.empty() ? b.via.empty() : l(a.a) < l(b.a); });
    for (auto &q : f) { q.net = net; route(q, pins, true); if (!q.joined) q.hx = hx[pins.size() > 1 ? std::clamp(q.hx, 0, (int)hx.size() - 1) : 0]; w.push_back(q); occupy(); }
  }
};

struct RouteJob { uint64_t seq = 0; std::vector<Box> box; std::vector<Wire> sig, pow[4]; std::vector<Term> pin[4]; std::vector<int> hx[4]; bool quick = false; std::vector<Wire> stay; bool only = false; };   // only: just the wire being bent, the others stay
struct RouteDone { uint64_t seq = 0; bool quick = false; std::vector<Wire> w; float ms = 0; int lost = 0, over = 0; };

static RouteDone solve(const RouteJob &j) {
  auto t0 = std::chrono::steady_clock::now(); RouteDone d; d.seq = j.seq; d.quick = j.quick;
  Box a{1e9f, 1e9f, -1e9f, -1e9f}; for (auto &b : j.box) { a.x0 = std::min(a.x0, b.x0); a.y0 = std::min(a.y0, b.y0); a.x1 = std::max(a.x1, b.x1); a.y1 = std::max(a.y1, b.y1); }
  auto grow = [&](const std::vector<Wire> &v) { for (auto &q : v) for (auto &p : q.via) { a.x0 = std::min(a.x0, p.x); a.y0 = std::min(a.y0, p.y); a.x1 = std::max(a.x1, p.x); a.y1 = std::max(a.y1, p.y); } };
  grow(j.sig); grow(j.stay); for (auto &v : j.pow) grow(v);
  float m = 5 + .8f * (j.sig.size() + j.stay.size() + 4) / 2; a = {a.x0 - m, a.y0 - m, a.x1 + m, a.y1 + m};
  Router R(a); for (auto &b : j.box) R.block(b);
  for (auto &q : j.sig) { R.keepClear(q.a); R.keepClear(q.b); }
  for (int k = 0; k < 4; k++) for (auto &q : j.pow[k]) R.keepClear(q.a);
  if (j.only) {
    for (auto &q : j.stay) R.keepClear(q.a);
    R.w = j.stay; R.occupy();
    for (auto q : j.sig) { bool net = false; for (auto &k : j.stay) net |= k.net == q.net; R.route(q, {q.b}, net && q.net < 1000); R.w.push_back(q); R.occupy(); }
  } else R.run(j.sig, j.quick ? 0 : 3);
  for (int k = 0; k < 4; k++) R.power(1000 + k, j.pow[k], j.pin[k], j.hx[k]);
  std::map<std::pair<int, int>, int> seen;
  for (auto &q : R.w) { d.lost += q.lost; for (size_t i = 1; i < q.pts.size(); i++) { int x0 = R.cx(q.pts[i - 1].x), y0 = R.cy(q.pts[i - 1].y), x1 = R.cx(q.pts[i].x), y1 = R.cy(q.pts[i].y); bool h = y0 == y1; for (int x = std::min(x0, x1); x <= std::max(x0, x1); x++) for (int y = std::min(y0, y1); y <= std::max(y0, y1); y++) { auto &o = seen[{y * R.nx + x, h}]; if (o && o != q.net) d.over++; o = q.net; } } }
  d.w = std::move(R.w); d.ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count(); return d;
}

struct RouteThread {
  std::mutex m; std::condition_variable cv; RouteJob job; bool have = false, quit = false; RouteDone out; bool fresh = false; std::thread th;
  void post(RouteJob j) { { std::lock_guard<std::mutex> l(m); job = std::move(j); have = true; if (!th.joinable()) th = std::thread([this] { work(); }); } cv.notify_one(); }
  bool take(RouteDone &d) { std::lock_guard<std::mutex> l(m); if (!fresh) return false; d = std::move(out); fresh = false; return true; }
  void work() { for (;;) { RouteJob j; { std::unique_lock<std::mutex> l(m); cv.wait(l, [&] { return have || quit; }); if (quit) return; j = std::move(job); have = false; } auto d = solve(j); std::lock_guard<std::mutex> l(m); out = std::move(d); fresh = true; } }
  ~RouteThread() { { std::lock_guard<std::mutex> l(m); quit = true; } cv.notify_one(); if (th.joinable()) th.join(); }
};
