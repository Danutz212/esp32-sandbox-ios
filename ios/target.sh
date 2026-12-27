# target.sh : sourced by the others with T=ios or T=sim (the simulator, on an Intel Mac)
MIN=${IOS_MIN:-15.0}
if [ $T = sim ]; then SDKN=iphonesimulator; ARCH=x86_64; CPU=x86_64; FL="-arch x86_64 -isysroot $(xcrun --sdk iphonesimulator --show-sdk-path) -mios-simulator-version-min=$MIN -Wno-implicit-function-declaration"   # it offers a few functions of the Mac below it, without headers
elif [ $T = ios ]; then SDKN=iphoneos; ARCH=arm64; CPU=aarch64; FL="-arch arm64 -isysroot $(xcrun --sdk iphoneos --show-sdk-path) -miphoneos-version-min=$MIN"; fi
apple() { [ $T = ios ] || [ $T = sim ]; }
