#!/bin/bash
# qemu.sh : fetches Espressif's emulator and adds our boards, and the changes for running inside an app
set -e; cd "$(dirname "$0")"; Q=build/qemu; [ -f $Q/.ready ] && exit 0
C=093b0c343e5457f16ead57d89cf2a75361cf3acf
rm -rf $Q; mkdir -p $Q; cd $Q; git init -q; git remote add origin https://github.com/espressif/qemu; git fetch -q --depth 1 origin $C; git checkout -q FETCH_HEAD
git apply --whitespace=nowarn ../../patches/qemu-esp32s3-board.patch; git apply --whitespace=nowarn ../../patches/qemu-embed.patch
touch .ready
