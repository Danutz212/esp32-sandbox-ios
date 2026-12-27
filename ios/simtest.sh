#!/bin/bash
# simtest.sh : runs the app on a simulated iPhone, takes pictures and shows its log. Needs a build for sim
cd "$(dirname "$0")"; A=$PWD/build/sim/Payload/Esp32Sandbox.app; O=$PWD/build/sim/shots; I=com.danutzdiy.esp32sandbox; mkdir -p $O
xcrun simctl list runtimes; RT=$(xcrun simctl list runtimes -j | python3 -c "import json,sys; r=[x for x in json.load(sys.stdin)['runtimes'] if x['isAvailable'] and x['platform']=='iOS']; print(r[-1]['identifier'] if r else '')")
for D in iPhone-XS iPhone-11-Pro iPhone-13-mini iPhone-SE-3rd-generation iPhone-16 iPhone-17; do U=$(xcrun simctl create test com.apple.CoreSimulator.SimDeviceType.$D $RT 2>/dev/null) && break; done
echo "device $D $RT $U"; [ -n "$U" ] || exit 1
xcrun simctl boot $U; timeout_() { perl -e 'alarm shift; exec @ARGV' "$@"; }; timeout_ 400 xcrun simctl bootstatus $U -b | tail -3
xcrun simctl install $U $A || exit 1; B=$(xcrun simctl get_app_container $U $I app); echo "$B"
shot() { xcrun simctl io $U screenshot $O/$1.png >/dev/null 2>&1; }
run() { xcrun simctl terminate $U $I 2>/dev/null; sleep 1; xcrun simctl launch $U $I "$@"; }
run; sleep 12; shot 0-first
run $B/demo/s3/handheld_test.ino.bin; sleep 25; shot 1-play
run $B/demo/esp32/any_demo.ino.bin --page 1; sleep 20; shot 2-bench
run --page 4; sleep 8; shot 3-settings
run --cycle 2; for i in $(seq 17); do sleep 10; [ $((i % 4)) = 0 ] && shot 4-cycle$i; done
DATA=$(xcrun simctl get_app_container $U $I data); echo "==== log.txt"; cat $DATA/Documents/log.txt; echo "==== log-before.txt"; cat $DATA/Documents/log-before.txt; ls -la $DATA/Documents
for f in ~/Library/Logs/DiagnosticReports/Esp32Sandbox*; do [ -f "$f" ] && { echo "==== $f"; head -c 9000 "$f"; }; done
grep -q "CYCLE done" $DATA/Documents/log.txt
