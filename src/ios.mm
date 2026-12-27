// What the iPhone does for the app: see plat.h
#import <UIKit/UIKit.h>
#import <SafariServices/SafariServices.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <SDL.h>
#include <SDL_syswm.h>
#include <execinfo.h>
#include <signal.h>
#include <unistd.h>
#include <mutex>
#include "plat.h"

static UIWindow *g_win;
static UIViewController *top() {
  UIViewController *c = g_win.rootViewController; while (c.presentedViewController && !c.presentedViewController.isBeingDismissed) c = c.presentedViewController; return c;
}

void platSafe(SDL_Window *w, float o[4]) {
  if (!g_win) { SDL_SysWMinfo i; SDL_VERSION(&i.version); if (SDL_GetWindowWMInfo(w, &i)) g_win = i.info.uikit.window; }
  UIEdgeInsets e = g_win ? g_win.safeAreaInsets : UIEdgeInsetsZero; o[0] = e.left; o[1] = e.top; o[2] = e.right; o[3] = e.bottom;
}

void platHaptic() {
  static UIImpactFeedbackGenerator *g = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight]; [g impactOccurred]; [g prepare];
}

void platWeb(const std::string &url) {
  NSURL *u = [NSURL URLWithString:[NSString stringWithUTF8String:url.c_str()]]; if (!u) return;
  SFSafariViewController *s = [[SFSafariViewController alloc] initWithURL:u]; [top() presentViewController:s animated:YES completion:nil];
}

void platShare(const std::string &file) {
  NSURL *u = [NSURL fileURLWithPath:[NSString stringWithUTF8String:file.c_str()]];
  UIActivityViewController *a = [[UIActivityViewController alloc] initWithActivityItems:@[u] applicationActivities:nil]; UIViewController *t = top();
  a.popoverPresentationController.sourceView = t.view; a.popoverPresentationController.sourceRect = CGRectMake(t.view.bounds.size.width / 2, t.view.bounds.size.height - 60, 1, 1);   // an iPad needs to know where
  [t presentViewController:a animated:YES completion:nil];
}

static std::mutex g_pm; static std::string g_file;
@interface EspPicker : NSObject <UIDocumentPickerDelegate>
@end
@implementation EspPicker
- (void)documentPicker:(UIDocumentPickerViewController *)c didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
  if (urls.count) { std::lock_guard<std::mutex> l(g_pm); g_file = urls[0].path.UTF8String; }
}
@end
void platPick() {
  static EspPicker *d = [EspPicker new];
  UIDocumentPickerViewController *p = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[UTTypeData] asCopy:YES]; p.delegate = d; [top() presentViewController:p animated:YES completion:nil];
}
std::string platPicked() { std::lock_guard<std::mutex> l(g_pm); std::string s; s.swap(g_file); return s; }

// log.txt in the app's folder in Files: what the emulator had to say, and where it was if the app crashed
static void crashed(int sig) {
  char t[] = "\nCRASH, signal 00\n"; t[15] = (char)('0' + sig / 10); t[16] = (char)('0' + sig % 10); (void)!write(2, t, sizeof t - 1);
  void *b[64]; int n = backtrace(b, 64); backtrace_symbols_fd(b, n, 2); signal(sig, SIG_DFL); raise(sig);
}
void platLog() {
  NSString *d = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject, *f = [d stringByAppendingPathComponent:@"log.txt"], *o = [d stringByAppendingPathComponent:@"log-before.txt"];
  [NSFileManager.defaultManager removeItemAtPath:o error:nil]; [NSFileManager.defaultManager moveItemAtPath:f toPath:o error:nil];
  if (freopen(f.UTF8String, "w", stderr)) { setvbuf(stderr, nullptr, _IOLBF, 0); dup2(fileno(stderr), 1); }
  fprintf(stderr, "Esp32 Sandbox on %s, iOS %s\n", UIDevice.currentDevice.model.UTF8String, UIDevice.currentDevice.systemVersion.UTF8String);
  for (int s : {SIGSEGV, SIGBUS, SIGABRT, SIGILL, SIGFPE, SIGTRAP}) signal(s, crashed);
  signal(SIGPIPE, SIG_IGN);
}
