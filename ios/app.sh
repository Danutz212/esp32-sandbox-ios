#!/bin/bash
# app.sh : builds the app itself and packs an unsigned .ipa. Needs deps.sh, qemu.sh and engine.sh first
set -e; cd "$(dirname "$0")"; ROOT=$PWD; T=${1:-ios}; . $ROOT/target.sh; B=$ROOT/build/$T; S=$ROOT/..; V=2.30.10; J=$(sysctl -n hw.ncpu)
CC="$(xcrun -f clang)"
if [ ! -f $B/sdl/lib/libSDL2.a ]; then
  mkdir -p $B/src; [ -d $B/src/SDL ] || { curl -fsSL https://github.com/libsdl-org/SDL/archive/refs/tags/release-$V.tar.gz | tar xz -C $B/src; mv $B/src/SDL-release-$V $B/src/SDL; }
  cmake -S $B/src/SDL -B $B/sdl-build -G Ninja -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=$SDKN -DCMAKE_OSX_ARCHITECTURES=$ARCH -DCMAKE_OSX_DEPLOYMENT_TARGET=$MIN -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$B/sdl -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF -DSDL_HIDAPI=OFF > $B/sdl.log 2>&1 || { tail -n 60 $B/sdl.log; exit 1; }
  cmake --build $B/sdl-build --target install > $B/sdl.log 2>&1 || { grep -n "error" -A5 $B/sdl.log | head -60; exit 1; }
fi
O=$B/app; mkdir -p $O; F="$FL -O2 -DESP_IOS -I$B/sdl/include/SDL2 -I$S/third/imgui -I$S/third/imgui/backends -I$S/third/fatfs"
one() { local f=$1; shift; "$@" $F -c $f -o $O/$(basename $f).o; }
P=(); for f in $S/third/fatfs/ff.c $S/third/fatfs/ffunicode.c; do one $f $CC & P+=($!); done
for f in $S/third/imgui/{imgui,imgui_draw,imgui_tables,imgui_widgets}.cpp $S/third/imgui/backends/{imgui_impl_sdl2,imgui_impl_sdlrenderer2}.cpp $S/src/{main,emu,util,sd}.cpp; do one $f $CC++ -std=c++20 & P+=($!); done
one $S/src/ios.mm $CC++ -std=c++20 -fobjc-arc & P+=($!)
for p in "${P[@]}"; do wait $p; done
A=$B/Payload/Esp32Sandbox.app; rm -rf $B/Payload; mkdir -p $A/Frameworks
FW=; for f in UIKit Foundation CoreFoundation CoreGraphics QuartzCore Metal OpenGLES AVFoundation AudioToolbox CoreAudio CoreMotion CoreVideo GameController SafariServices UniformTypeIdentifiers; do FW="$FW -framework $f"; done
$CC++ $FL -o $A/Esp32Sandbox $O/*.o $B/sdl/lib/libSDL2main.a $B/sdl/lib/libSDL2.a $FW -weak_framework CoreHaptics -weak_framework CoreBluetooth -lobjc -Wl,-rpath,@executable_path/Frameworks
cp $A/Esp32Sandbox $B/Esp32Sandbox-symbols; [ $T = sim ] || xcrun strip -x $A/Esp32Sandbox
cp $B/engine/*.dylib $A/Frameworks/; cp -r $S/assets $S/demo $S/licenses $A/; cp $ROOT/icons/*.png $A/
sed -e "s/@MIN@/$MIN/" -e "s/@BUILD@/${GITHUB_RUN_NUMBER:-1}/" $ROOT/Info.plist > $A/Info.plist; [ $T = sim ] && sed -i "" "s/iPhoneOS</iPhoneSimulator</" $A/Info.plist; plutil -convert binary1 $A/Info.plist; printf 'APPL????' > $A/PkgInfo
for f in $A/Frameworks/*.dylib $A/Esp32Sandbox; do codesign -f -s - $f; done            # a stand-in signature: Sideloadly puts the real one on
otool -L $A/Esp32Sandbox $A/Frameworks/*.dylib | grep -v "/usr/lib\|/System" ; [ $T = sim ] && exit 0
(cd $B; rm -f ../../Esp32Sandbox.ipa; zip -qr ../../Esp32Sandbox.ipa Payload); ls -la $ROOT/Esp32Sandbox.ipa
