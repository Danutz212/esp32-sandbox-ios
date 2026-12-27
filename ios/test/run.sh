#!/bin/bash
# run.sh : the restart test, on a Mac. Needs deps.sh mac, qemu.sh and engine.sh mac
cd "$(dirname "$0")"; E=$PWD/../build/mac/engine; W=$PWD/../build/mac/work; A=$PWD/../../assets; mkdir -p $W; bad=0
xcrun clang++ -std=c++17 -arch x86_64 -O1 -o $W/restart restart.cpp || exit 1
one() { # library, machine, flash, other options
  L=$1; M=$2; F=$3; shift 3; echo "==== $M"; gunzip -c $F.gz > $W/flash.bin; cp $A/*rom*.bin $W/ 2>/dev/null; rm -f $W/ser*
  "$W/restart" $E/libesp-$L.dylib 6 15 $W/ser esp -M $M -L $W -display none -monitor none -accel tcg,tb-size=48 -drive file=$W/flash.bin,if=mtd,format=raw -global driver=timer.$M.timg,property=wdt_disable,value=true "$@" -serial > $W/out.txt 2>&1 & P=$!
  for i in $(seq 40); do sleep 5; kill -0 $P 2>/dev/null || break; done
  if kill -0 $P 2>/dev/null; then echo "HANGS"; sample $P 2 -mayDie 2>/dev/null | head -200 | cut -c1-170; kill -9 $P; bad=1; fi
  cat $W/out.txt; grep -q "ALL ROUNDS DONE" $W/out.txt || { bad=1; for f in ~/Library/Logs/DiagnosticReports/restart*; do [ -f "$f" ] && head -c 7000 "$f"; done; }
  for f in $W/ser*.txt; do echo "$(basename $f): $(tr -d '\r' < $f | grep -v '^$' | tail -n 3 | tr '\n' '|')"; done
}
uptime; one riscv32 esp32c6 c6-flash; one xtensa esp32 esp32-flash; exit $bad
