#pragma once
// What the phone's system does for the app. ios.mm on an iPhone; stand-ins below, to try the phone version on a PC
#include <string>
struct SDL_Window;
void platSafe(SDL_Window *w, float out[4]);                      // left, top, right, bottom, in points
void platHaptic();
void platWeb(const std::string &url);                            // in a page over the app, so the emulator keeps running
void platShare(const std::string &file);
void platPick();                                                 // choose a file; it arrives as platPicked()
std::string platPicked();
void platLog();                                                  // keeps a log.txt, which is all there is to go by when something goes wrong on a phone
