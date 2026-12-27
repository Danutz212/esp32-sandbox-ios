#!/bin/bash
# engine.sh ios|linux : builds the emulator as libraries the app can load, into build/$1/engine
set -e; cd "$(dirname "$0")"; ROOT=$PWD; T=$1; B=$ROOT/build/$T; P=$B/prefix; Q=$ROOT/build/qemu; O=$B/qemu; mkdir -p $O $B/engine; cd $O
export PKG_CONFIG_LIBDIR=$P/lib/pkgconfig; unset PKG_CONFIG_PATH
C="--target-list=xtensa-softmmu,riscv32-softmmu --disable-werror --without-default-features --enable-tcg --enable-tcg-interpreter --enable-system --enable-pixman --enable-gcrypt --enable-slirp --enable-fdt=internal"
if [ $T = ios ]; then
  SDK=$(xcrun --sdk iphoneos --show-sdk-path); FL="-arch arm64 -isysroot $SDK -miphoneos-version-min=${IOS_MIN:-15.0}"
  C="$C --cross-prefix= --cpu=aarch64 --cc=$(xcrun -f clang) --host-cc=clang --objcc=$(xcrun -f clang) --with-coroutine=sigaltstack"; CF="$FL -O2 -I$P/include"; LF="$FL -L$P/lib"
else C="$C --disable-download --disable-pie --with-coroutine=sigaltstack"; CF="-fPIC -O2 -I$P/include"; LF="-L$P/lib"; fi
[ -f build.ninja ] || PATH=$P/bin:$PATH $Q/configure $C --extra-cflags="$CF" --extra-ldflags="$LF" > conf.log 2>&1 || { tail -n 60 conf.log; tail -n 40 config.log; exit 1; }
SUF=; [ $T = ios ] && SUF=-unsigned                               # on Apple systems the plain name is the signed copy
for A in xtensa riscv32; do
  ninja -k 0 qemu-system-$A${SUF} > ninja.log 2>&1 || { echo "---- $A: $(grep -c ^FAILED ninja.log) files failed. Each different error once:"; grep "error:\|rror: \|Undefined\|ld: " ninja.log | sed 's#.*/ios/build/##' | sort | uniq -c | sort -rn | cut -c1-260 | head -70; grep -n -A14 "Undefined symbols" ninja.log | head -60; tail -n 5 ninja.log | cut -c1-300; exit 1; }
  # the program's own link command, turned into one for a library, with our entry in place of main()
  ninja -t compdb | python3 -c "
import json,sys
for e in json.load(sys.stdin):
    if e['file'].endswith('system/main.c') and '$A' in e['output']: print(e['command'].replace(e['output'],'embed-$A.o').replace(e['file'],'$Q/system/esp-embed.c')); break" > cc.sh
  bash cc.sh
  ninja -t commands qemu-system-$A$SUF | grep -- "-o qemu-system-$A" | tail -1 > ld.sh
  python3 - "$A" "$T" <<'X'
import sys,re
A,T=sys.argv[1:]; s=open('ld.sh').read().strip(); s=s.split(' && ')[0] if ' && ' in s and '-o qemu-system' in s.split(' && ')[0] else s
main=re.search(r'\S*system_main\.c\.o',s).group(0); s=s.replace(main,'')
if T=='ios': s=s.replace('-o qemu-system-'+A+'-unsigned',f'-dynamiclib -install_name @rpath/libesp-{A}.dylib -Wl,-exported_symbol,_esp_run -Wl,-exported_symbol,_esp_stop -Wl,-exported_symbol,_esp_failed -o ../engine/libesp-{A}.dylib embed-{A}.o',1)
else: s=s.replace('-o qemu-system-'+A,f'-shared -Wl,-Bsymbolic -o ../engine/libesp-{A}.so embed-{A}.o',1).replace('-no-pie','').replace('-Wl,--no-undefined','')
open('ld.sh','w').write(s)
X
  [ $T = ios ] && sed -i.bak -e 's/-Wl,-pie//' -e 's/ -pie / /' ld.sh
  bash ld.sh || { cut -c1-600 ld.sh; exit 1; }
done
[ $T = ios ] && xcrun strip -x $B/engine/*.dylib
ls -la $B/engine
