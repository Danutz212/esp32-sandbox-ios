#include "util.h"
#include <cstring>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef int socklen_t;
#define closesock closesocket
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <dlfcn.h>
#include <pthread.h>
#include <sys/resource.h>
#define closesock close
#endif

#ifndef _WIN32
// The emulator as a library inside this app, for systems where an app can't start another program (see system/esp-embed.c)
struct Engine { void *lib = nullptr; int (*run)(int, char **) = nullptr; bool (*stop)() = nullptr, (*failed)() = nullptr; pthread_t th{}; std::atomic<bool> live{false}; std::vector<std::string> args; };
static std::map<std::string, Engine> g_engines; static Engine *g_engine = nullptr;
static void *engineMain(void *a) { auto &e = *(Engine *)a; std::vector<char *> v; for (auto &s : e.args) v.push_back(s.data()); v.push_back(nullptr); pthread_cleanup_push([](void *x) { ((Engine *)x)->live = false; }, a); e.run((int)v.size() - 1, v.data()); pthread_cleanup_pop(1); return nullptr; }
static bool engineStart(const std::string &file, std::vector<std::string> args, std::string &err) {
  auto &e = g_engines[file];
  if (!e.lib) {
    rlimit r; if (!getrlimit(RLIMIT_NOFILE, &r)) { r.rlim_cur = std::min<rlim_t>(r.rlim_max, 4096); setrlimit(RLIMIT_NOFILE, &r); }
    e.lib = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL); if (!e.lib) { err = std::string("The emulator can't be loaded: ") + dlerror(); return false; }
    e.run = (int (*)(int, char **))dlsym(e.lib, "esp_run"); e.stop = (bool (*)())dlsym(e.lib, "esp_stop"); e.failed = (bool (*)())dlsym(e.lib, "esp_failed");
  }
  if (e.failed()) { err = "The emulator stopped with an error. Close the app completely and open it again."; return false; }
  args.insert(args.begin(), "esp"); e.args = args; e.live = true; g_engine = &e;
  pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 8 << 20); int r = pthread_create(&e.th, &a, engineMain, &e); pthread_attr_destroy(&a);
  if (r) { e.live = false; g_engine = nullptr; err = "The emulator can't be started."; } return !r;
}
static void engineStop() { if (!g_engine) return; auto &e = *g_engine; while (e.live && !e.stop()) std::this_thread::sleep_for(std::chrono::milliseconds(5)); pthread_join(e.th, nullptr); g_engine = nullptr; }
#endif

// A port that nothing listens on yet, from a given one up
static int freePort(int from) {
  for (int p = from; p < from + 40; p++) {
    auto s = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = htons((uint16_t)p);
    bool ok = !bind(s, (sockaddr *)&a, sizeof a) && !listen(s, 1);
#ifdef _WIN32
    closesocket(s);
#else
    close(s);
#endif
    if (ok) return p;
  }
  return 0;
}
static intptr_t listenLocal(int &port) {
  auto s = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  socklen_t n = sizeof a;
  if (bind(s, (sockaddr *)&a, sizeof a) || listen(s, 1) || getsockname(s, (sockaddr *)&a, &n)) return -1;
  port = ntohs(a.sin_port);
  return (intptr_t)s;
}

bool Emu::start(const Launch &c, const fs::path &exe, const fs::path &work, std::string &err) {
  stop();
#ifdef _WIN32
  static bool ws = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d) == 0; }();
  (void)ws;
#endif
  const bool inside = exe.extension() == ".so" || exe.extension() == ".dylib"; int far_[3] = {-1, -1, -1};
  int port[3];
  for (int i = 0; i < 3; i++) {
#ifndef _WIN32
    if (inside) { int p[2]; if (!socketpair(AF_UNIX, SOCK_STREAM, 0, p)) { con[i] = p[0]; far_[i] = p[1]; int n = 1 << 18; setsockopt(p[1], SOL_SOCKET, SO_SNDBUF, &n, sizeof n);
#ifdef SO_NOSIGPIPE
      n = 1; setsockopt(p[0], SOL_SOCKET, SO_NOSIGPIPE, &n, sizeof n);
#endif
      continue; } }
#endif
    lst[i] = listenLocal(port[i]);
    if (lst[i] < 0) { err = "Can't open a local connection for the emulator."; stop(); return false; }
  }
  auto chr = [&](const char *id, int p) { if (inside) return std::string("socket,id=") + id + ",fd=" + std::to_string(far_[id[0] == 'b' ? 0 : id[1] == 'a' ? 1 : 2]); return std::string("socket,id=") + id + ",host=127.0.0.1,port=" + std::to_string(p) + ",nodelay=on"; };
  // Everything runs inside the work folder, so paths stay plain ASCII.
  const std::string at = inside ? work.string() + "/" : "";
  std::vector<std::string> a = {"-M", c.machine, "-L", inside ? work.string() : ".", "-display", "none", "-monitor", "none",
    "-chardev", chr("board", port[0]), "-chardev", chr("uart", port[1]), "-chardev", chr("usb", port[2]),
    "-serial", "chardev:uart", "-drive", "file=" + at + "flash.bin,if=mtd,format=raw",
    "-global", "driver=timer." + c.machine + ".timg,property=wdt_disable,value=true"};
  if (c.psramMb > 0) a.insert(a.end(), {"-m", std::to_string(c.psramMb) + "M"});
  webPort = apPort = 0;
  if (c.wifi) {                                                // a router with internet behind it, and a device that joins the firmware's own access point
    webPort = freePort(8080); apPort = freePort(webPort + 1); std::string r = c.internet ? "" : ",restrict=on";
    auto fwd = [&](int p, const char *to) { return p ? ",hostfwd=tcp:127.0.0.1:" + std::to_string(p) + "-" + to + ":80" : std::string(); };
    a.insert(a.end(), {"-netdev", "user,id=wan" + r + fwd(webPort, ""), "-global", "driver=esp32-radio,property=netdev,value=wan",
      "-netdev", "user,id=apnet,net=192.168.4.0/24,host=192.168.4.2,dns=192.168.4.3,dhcpstart=192.168.4.200,restrict=on" + fwd(apPort, "192.168.4.1"), "-global", "driver=esp32-radio,property=apnet,value=apnet"});
  }
  if (c.octal) a.insert(a.end(), {"-global", "driver=ssi_psram,property=is_octal,value=true"});
  if (c.sd) a.insert(a.end(), {"-drive", "file=" + at + "sd.img,if=sd,index=1,format=raw"});
  for (auto &[k, v] : c.props) a.insert(a.end(), {"-global", "driver=esp32s3-board,property=" + k + ",value=" + v});

  { std::lock_guard<std::mutex> l(m); for (auto &f : frame) { f.px.clear(); f.w = f.h = 0; f.no++; } bright[0] = bright[1] = 0; buzFreq = 0; buzLevel = 0; sdWrites = 0; uart.clear(); usb.clear(); notes.clear(); wifi.clear(); ap.clear();
    for (auto &p : pins) p = PinState(); memset(rgb, 0, sizeof rgb); for (auto &x : strip) x.clear(); irSent.clear(); { std::lock_guard<std::mutex> k(pm); pcm.clear(); pcmRate = 0; }
    for (auto &e : edges) e.clear();
    nowUs = 0; spiRate[0] = spiRate[1] = 0; memset(pwmFreq, 0, sizeof pwmFreq); }
#ifdef _WIN32
  std::wstring cmd = L"\"" + exe.wstring() + L"\"";
  for (auto &s : a) cmd += L" \"" + std::wstring(s.begin(), s.end()) + L"\"";
  STARTUPINFOW si{}; PROCESS_INFORMATION pi{};
  SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
  HANDLE log = CreateFileW((work / "emulator.log").c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, nullptr);
  HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
  si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdInput = nul; si.hStdOutput = si.hStdError = log;
  // The emulator can never outlive this app
  HANDLE j = CreateJobObjectW(nullptr, nullptr);
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
  li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  SetInformationJobObject(j, JobObjectExtendedLimitInformation, &li, sizeof li);
  for (auto s : lst) SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0);
  BOOL ok = CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, work.c_str(), &si, &pi);
  DWORD ge = GetLastError();
  CloseHandle(log); CloseHandle(nul);
  if (!ok) {
    CloseHandle(j);
    err = ge == ERROR_FILE_NOT_FOUND || ge == ERROR_PATH_NOT_FOUND ? "The emulator is missing. Unzip the whole folder, and check your antivirus hasn't removed it."
                                    : "Windows wouldn't start the emulator (error " + std::to_string(ge) + "). Your antivirus may have blocked it.";
    stop(); return false;
  }
  AssignProcessToJobObject(j, pi.hProcess);
  ResumeThread(pi.hThread);
  CloseHandle(pi.hThread);
  proc = (intptr_t)pi.hProcess; job = (intptr_t)j;
#else
  if (inside) { a.insert(a.end(), {"-accel", "tcg,tb-size=48"}); if (!engineStart(exe.string(), a, err)) { stop(); return false; } proc = -1; }
  else {
#ifndef ESP_IOS
  std::vector<char *> av; std::string ex = exe.string();
  av.push_back(ex.data());
  for (auto &s : a) av.push_back(s.data());
  av.push_back(nullptr);
  pid_t p = fork();
  if (p == 0) {
    if (chdir(work.c_str())) _exit(1);
    int l = open("emulator.log", O_CREAT | O_TRUNC | O_WRONLY, 0644); dup2(l, 1); dup2(l, 2);
    execv(ex.c_str(), av.data()); _exit(127);
  }
  proc = p;
#endif
  }
#endif
  runId++; quit = false; running = true;
  for (int i = 0; i < 3; i++) th[i] = std::thread(&Emu::reader, this, i);
  return true;
}

void Emu::reader(int i) {
  // Wait for the emulator to connect, but notice if it dies first
  intptr_t s = -1; { std::lock_guard<std::mutex> l(m); s = con[i]; }   // connected from the start when the emulator is a library
  for (; s < 0;) {
    if (quit) return;
    fd_set f; FD_ZERO(&f); FD_SET(lst[i], &f);
    timeval t{0, 100000};
    int r = select((int)lst[i] + 1, &f, nullptr, nullptr, &t);
    if (r < 0) return;
    if (r > 0) break;
  }
  if (s < 0) { s = (intptr_t)accept(lst[i], nullptr, nullptr); std::lock_guard<std::mutex> l(m); con[i] = s; }
  Bytes b; std::vector<char> tmp(1 << 18);
  for (;;) {
    // Never block in recv: the end of the connection isn't always reported when the emulator is killed
    fd_set f; FD_ZERO(&f); FD_SET(s, &f); timeval tv{0, 100000};
    int r = select((int)s + 1, &f, nullptr, nullptr, &tv);
    if (quit || r < 0) break;
    if (!r) continue;
    int n = (int)recv(s, tmp.data(), (int)tmp.size(), 0);
    if (n <= 0) break;
    if (i == 0) { b.insert(b.end(), tmp.begin(), tmp.begin() + n); board(b); continue; }
    std::lock_guard<std::mutex> l(m);
    auto &t = i == 1 ? uart : usb;
    t.append(tmp.data(), n);
    if (t.size() > 4u << 20) t.erase(0, 1u << 20);
  }
  if (i == 0) running = false;
}

void Emu::board(Bytes &b) {
  size_t at = 0;
  while (b.size() - at >= 8) {
    uint32_t n; memcpy(&n, &b[at + 4], 4);
    if (b[at] != 'E' || b[at + 1] != 'S' || n > (1u << 20)) { b.clear(); return; }
    if (b.size() - at < 8 + n) break;
    const uint8_t *p = &b[at + 8];
    std::lock_guard<std::mutex> l(m);
    switch (b[at + 2]) {
    case 'F': case 'O': {
      auto &f = frame[b[at + 2] == 'O']; int w = p[0] | p[1] << 8, h = p[2] | p[3] << 8;
      if (n == 4u + w * h * 2) { f.px.resize(w * h); memcpy(f.px.data(), p + 4, w * h * 2); f.w = w; f.h = h; f.no++; }
      break; }
    case 'S': if (n < 10) break; bright[0] = p[0]; bright[1] = p[8]; buzLevel = p[2]; sdWrites = p[3]; memcpy(&buzFreq, p + 4, 4); break;
    case 'G': {
      if (n < 49 * 5 + 8 + 80) break;
      static auto last = std::chrono::steady_clock::now(); auto t = std::chrono::steady_clock::now();
      double dt = std::max(0.02, std::chrono::duration<double>(t - last).count()); last = t;
      for (int i = 0; i < 49; i++, p += 5) {
        auto &q = pins[i]; int f = p[0];
        q.level = f & 1; q.driven = f & 2; q.pullup = f & 4; q.pulldown = f & 8; q.input = f & 16; q.irq = f & 32; q.miso2 = f & 64; q.miso3 = f & 128;
        q.sig = p[1] | p[2] << 8; q.toggles = p[3]; q.fun = p[4] & 7; q.outEn = p[4] & 8; q.analog = p[4] & 128;
      }
      for (int i = 0; i < 2; i++, p += 4) { uint32_t v; memcpy(&v, p, 4); spiRate[i] = (uint32_t)(spiRate[i] * 0.7 + v / dt * 0.3); }
      for (int i = 0; i < 16; i++, p += 5) { memcpy(&pwmFreq[i], p, 4); pwmDuty[i] = p[4]; }
      break; }
    case 'T': {
      uint32_t u; memcpy(&u, p, 4);
      nowUs += (uint32_t)(u - (uint32_t)nowUs); nowAt = std::chrono::steady_clock::now();
      for (uint32_t o = 4; o + 6 <= n; o += 6) {
        uint32_t v; memcpy(&v, p + o, 4);
        if (p[o + 4] >= 49) continue;
        auto &e = edges[p[o + 4]];
        e.push_back({nowUs + (int32_t)(v - (uint32_t)nowUs), p[o + 5] != 0});
        if (e.size() > 60000) e.erase(e.begin(), e.begin() + 20000);
      }
      break; }
    case 'R': if (n == 4 && p[0] < 49) rgb[p[0]] = p[1] << 16 | p[2] << 8 | p[3]; break;
    case 'W': if (n > 1 && p[0] < 49) strip[p[0]].assign(p + 1, p + n); break;
    case 'Q': if (n == 9) {
      uint32_t c = p[3] | p[4] << 8 | p[5] << 16 | (uint32_t)p[6] << 24; char t[120]; int k = p[1], marks = p[7] | p[8] << 8;
      if (k == 3) snprintf(t, sizeof t, "NEC repeat"); else if (k == 1 && ((c ^ c >> 8) & 0xff) == 0xff) snprintf(t, sizeof t, "NEC, address 0x%02X, command 0x%02X", c & 255, c >> 16 & 255); else if (k == 1) snprintf(t, sizeof t, "NEC, address 0x%04X, command 0x%02X", c & 0xffff, c >> 16 & 255);
      else if (k == 2) snprintf(t, sizeof t, "Samsung, address 0x%02X, command 0x%02X", c & 255, c >> 16 & 255); else if (k == 4) snprintf(t, sizeof t, "Sony %d bit, command 0x%02X, address 0x%02X", p[2], c & 127, c >> 7); else snprintf(t, sizeof t, "a code of %d pulses", marks);
      irSent = t; irCount++; } break;
    case 'U': if (n >= 8) { std::lock_guard<std::mutex> k(pm); memcpy(&pcmRate, p, 4); for (uint32_t i = 4; i + 3 < n; i += 4) { int16_t a, b; memcpy(&a, p + i, 2); memcpy(&b, p + i + 2, 2); int v = (a + b) / 2; pcm.push_back((int16_t)v); if (abs(v) > 60) pcmLoud++; } pcmCount += (n - 4) / 4; } break;
    case 'L': {
      std::string t((const char *)p, n); notes += t + "\n"; auto name = [&] { auto a = t.find('"'), b = t.rfind('"'); return a < b ? t.substr(a + 1, b - a - 1) : std::string(); };
      if (t.rfind("Wi-Fi: joined", 0) == 0) wifi = name(); else if (t.rfind("Wi-Fi: left", 0) == 0) wifi.clear(); else if (t.rfind("Wi-Fi: the firmware's network", 0) == 0) ap = name(); else if (t.rfind("Wi-Fi: its network", 0) == 0) ap.clear();
      break; }
    }
    at += 8 + n;
  }
  b.erase(b.begin(), b.begin() + at);
}

bool Emu::alive() {
  if (!proc) return false;
#ifndef _WIN32
  if (proc == -1) return g_engine && g_engine->live;
#endif
#ifdef _WIN32
  return WaitForSingleObject((HANDLE)proc, 0) == WAIT_TIMEOUT;
#else
  return waitpid((pid_t)proc, nullptr, WNOHANG) == 0;
#endif
}

void Emu::stop() {
#ifndef _WIN32
  if (proc == -1) { engineStop(); proc = 0; }                   // while its messages are still being read, or it could wait for that forever
#endif
  quit = true;
  if (proc) {
#ifdef _WIN32
    TerminateProcess((HANDLE)proc, 0); WaitForSingleObject((HANDLE)proc, 3000);
    CloseHandle((HANDLE)proc); CloseHandle((HANDLE)job);
#else
    kill((pid_t)proc, SIGTERM); waitpid((pid_t)proc, nullptr, 0);
#endif
    proc = job = 0;
  }
  for (auto &t : th) if (t.joinable()) t.join();
  std::lock_guard<std::mutex> l(m);
  for (auto &s : con) { if (s >= 0) closesock(s); s = -1; }
  for (auto &s : lst) { if (s >= 0) closesock(s); s = -1; }
  running = false; buzFreq = 0; buzLevel = 0; bright[0] = bright[1] = 0;
}

void Emu::pin(int g, bool down) {
  std::lock_guard<std::mutex> l(m);
  char b[3] = {'P', (char)g, (char)(down ? 0 : 2)};
  if (con[0] >= 0 && g >= 0) send(con[0], b, 3, 0);
}
bool Emu::tell(const void *d, int n) { std::lock_guard<std::mutex> l(m); return con[0] >= 0 && send(con[0], (const char *)d, n, 0) == n; }
void Emu::drive(int g, int level) { static std::map<int, int> was; static int run = 0; if (run != runId) { was.clear(); run = runId; } auto i = was.find(g); if (g < 0 || (i == was.end() ? level == 2 : i->second == level)) return; uint8_t b[3] = {'D', (uint8_t)g, (uint8_t)level}; if (tell(b, 3)) was[g] = level; }
void Emu::analog(int g, int mv) { static std::map<int, int> was; static int run = 0; if (run != runId) { was.clear(); run = runId; } auto i = was.find(g); if (g < 0 || (i == was.end() ? mv < 0 : i->second == mv)) return; uint8_t b[4] = {'A', (uint8_t)g, (uint8_t)mv, (uint8_t)(mv >> 8)}; if (tell(b, 4)) was[g] = mv; }
void Emu::touch(bool down, float x, float y) {
  int X = (int)(x * 4095), Y = (int)(y * 4095); uint8_t b[6] = {'T', down, (uint8_t)X, (uint8_t)(X >> 8), (uint8_t)Y, (uint8_t)(Y >> 8)};
  static uint8_t last[6]; if (!memcmp(b, last, 6) || (!down && !last[1])) return;
  memcpy(last, b, 6); tell(b, 6);
}
void Emu::sendSerial(const std::string &s, bool u) {
  std::lock_guard<std::mutex> l(m);
  auto c = con[u ? 2 : 1];
  if (c >= 0) send(c, s.data(), (int)s.size(), 0);
}
