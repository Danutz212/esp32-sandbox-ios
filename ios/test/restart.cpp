// Starts and stops the emulator several times inside one program, the way the app does
#include <dlfcn.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/time.h>
#include <mach/mach.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
static int (*run)(int, char **); static bool (*stop)(), (*failed)(); static std::vector<std::string> args; static int res;
static void *th(void *) { std::vector<char *> v; for (auto &s : args) v.push_back(s.data()); v.push_back(nullptr); res = 99; res = run((int)v.size() - 1, v.data()); return nullptr; }
static double now() { timeval t; gettimeofday(&t, nullptr); return t.tv_sec + t.tv_usec / 1e6; }
int main(int c, char **v) {
  setvbuf(stdout, nullptr, _IOLBF, 0); void *h = dlopen(v[1], RTLD_NOW | RTLD_LOCAL); if (!h) { puts(dlerror()); return 1; }
  run = (int (*)(int, char **))dlsym(h, "esp_run"); stop = (bool (*)())dlsym(h, "esp_stop"); failed = (bool (*)())dlsym(h, "esp_failed");
  int rounds = atoi(v[2]), secs = atoi(v[3]); std::string out = v[4]; for (int i = 5; i < c; i++) args.push_back(v[i]); args.push_back("");
  for (int r = 0; r < rounds; r++) {
    std::string f = out + std::to_string(r) + ".txt"; args.back() = "file:" + f; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 8 << 20);
    pthread_t t; double t0 = now(); pthread_create(&t, &a, th, nullptr); sleep(secs); double t1 = now(); while (!stop()) { usleep(5000); if (failed()) { puts("FAILED"); _exit(2); } } pthread_join(t, nullptr); double t2 = now();
    task_vm_info_data_t m; mach_msg_type_number_t n = TASK_VM_INFO_COUNT; task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&m, &n); thread_act_array_t l; mach_msg_type_number_t k = 0; task_threads(mach_task_self(), &l, &k);
    printf("round %d: result %d, stopped in %.0f ms, threads left %d, memory %.0f MB\n", r + 1, res, (t2 - t1) * 1000, (int)k, m.phys_footprint / 1048576.); (void)t0;
  }
  puts("ALL ROUNDS DONE"); _exit(0);
}
