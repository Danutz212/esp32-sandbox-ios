# target.sh : sourced by the others with T=ios, T=sim (the simulator) or T=mac (only the emulator, for a test), both on an Intel Mac
MIN=${IOS_MIN:-15.0}
if [ $T = sim ]; then SDKN=iphonesimulator; ARCH=x86_64; CPU=x86_64; FL="-arch x86_64 -isysroot $(xcrun --sdk iphonesimulator --show-sdk-path) -mios-simulator-version-min=$MIN -Wno-implicit-function-declaration"   # it offers a few functions of the Mac below it, without headers
elif [ $T = ios ]; then SDKN=iphoneos; ARCH=arm64; CPU=aarch64; FL="-arch arm64 -isysroot $(xcrun --sdk iphoneos --show-sdk-path) -miphoneos-version-min=$MIN"; fi
if [ $T = mac ]; then ARCH=x86_64; CPU=x86_64; FL="-arch x86_64 -isysroot $(xcrun --sdk macosx --show-sdk-path) -mmacosx-version-min=15.0 -Wno-implicit-function-declaration"; fi
apple() { [ $T = ios ] || [ $T = sim ] || [ $T = mac ]; }
