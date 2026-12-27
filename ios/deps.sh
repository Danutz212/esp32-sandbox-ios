#!/bin/bash
# deps.sh ios|linux : builds the emulator's libraries, static, into build/$1/prefix
set -e; cd "$(dirname "$0")"; ROOT=$PWD; T=$1; B=$ROOT/build/$T; P=$B/prefix; mkdir -p $B/src $P/lib/pkgconfig
J=$(getconf _NPROCESSORS_ONLN)
. ./target.sh
if apple; then                                                # build and host both given, so that nothing built here is run on this Mac
  HOST="--host=$CPU-apple-darwin --build=$(uname -m)-apple-darwin99"; CC="$(xcrun -f clang)"
  export CPPFLAGS="$FL" CFLAGS="$FL -O2 -fno-common" CXXFLAGS="$FL -O2" LDFLAGS="$FL" OBJCFLAGS="$FL -O2"
  ML="$(printf "'%s'," $FL)"; SYS="system = 'darwin'
cpu_family = '$CPU'
cpu = '$CPU'"
  EXTRA="[properties]
needs_exe_wrapper = true"
else
  CC=gcc; HOST=; export CFLAGS="-fPIC -O2"; ML="'-fPIC',"; SYS=
fi
export CC PKG_CONFIG_LIBDIR=$P/lib/pkgconfig
if apple; then cat > $B/cross.ini <<X
[binaries]
c = '$CC'
cpp = '$CC++'
objc = '$CC'
ar = '$(xcrun -f ar)'
strip = '$(xcrun -f strip)'
pkg-config = 'pkg-config'
$EXTRA
[built-in options]
c_args = [${ML} '-O2']
objc_args = [${ML} '-O2']
c_link_args = [${ML}]
objc_link_args = [${ML}]
[host_machine]
$SYS
endian = 'little'
X
MC="--cross-file $B/cross.ini"; else MC="-Dc_args=-fPIC"; fi
un() { [ -d $B/src/$1 ] || { mkdir -p $B/src/$1; tar xf $ROOT/vendor/$2 -C $B/src/$1 --strip-components 1; }; cd $B/src/$1; }
done_() { [ -f $B/$1.ok ]; }
ok() { touch $B/$1.ok; echo "== $1 done"; }
quiet() { echo "   $(date +%T) ${PWD##*/}: $(echo "$*" | cut -c1-40)"; perl -e 'alarm 420; exec @ARGV' "$@" < /dev/null > $B/log.txt 2>&1 || { echo "---- ${PWD##*/}: $*"; grep -n -A5 "error[: ]\|ERROR\|Error \|Undefined" $B/log.txt | cut -c1-300 | tail -n 40; echo "..."; tail -n 12 $B/log.txt | cut -c1-300; exit 1; }; }
conf() { quiet ./configure $HOST --prefix=$P --disable-shared --enable-static "$@"; quiet make -j$J; quiet make install; }

done_ pcre2 || ( un pcre2 pcre2_10.42.orig.tar.gz; conf --enable-unicode --disable-jit; ok pcre2 ) || BAD="$BAD pcre2"
done_ ffi || ( un ffi libffi-3.4.6.tar.gz; conf --disable-docs --disable-multi-os-directory --disable-exec-static-tramp; ok ffi ) || BAD="$BAD ffi"
done_ gpgerror || ( un gpgerror libgpg-error_1.47.orig.tar.bz2; conf --disable-doc --disable-tests --disable-nls --disable-languages; ok gpgerror ) || BAD="$BAD gpgerror"
done_ gcrypt || ( un gcrypt libgcrypt20_1.10.3.orig.tar.bz2
  apple && sed -i.bak '/^SUBDIRS/s/ tests//' Makefile.in      # the test programs call system(), which iPhones don't have
  apple && export ac_cv_func_getentropy=no                  # no header for it there; /dev/urandom does as well
  conf --disable-doc --disable-asm --with-libgpg-error-prefix=$P; ok gcrypt ) || BAD="$BAD gcrypt"
done_ pixman || ( un pixman pixman_0.42.2.orig.tar.gz; sed -i.bak 's/^SUBDIRS = pixman demos test/SUBDIRS = pixman/' Makefile.in
  conf --disable-gtk --disable-libpng --disable-openmp --disable-arm-a64-neon --disable-arm-neon --disable-arm-simd; ok pixman ) || BAD="$BAD pixman"
done_ glib || ( un glib glib2.0_2.80.0.orig.tar.xz; mkdir -p subprojects/proxy-libintl; tar xf $ROOT/vendor/proxy-libintl.tar.gz -C subprojects
  # only the core library is needed, not the object system or the desktop parts
  for d in gobject gio girepository fuzzing tests gthread; do sed -i.bak "/^subdir('$d')/d" meson.build; done
  sed -i.bak -e "s/^libffi_dep = .*/libffi_dep = []/" -e "s/^libz_dep = .*/libz_dep = []/" meson.build
  quiet meson setup b $MC --prefix=$P --libdir=lib --default-library=static --buildtype=release -Dtests=false -Dnls=disabled -Dselinux=disabled -Dxattr=false -Dlibmount=disabled -Dman-pages=disabled -Dintrospection=disabled -Dlibelf=disabled -Ddtrace=false -Dsystemtap=false -Dglib_debug=disabled
  quiet ninja -C b install; ok glib ) || BAD="$BAD glib"
done_ slirp || ( un slirp libslirp_4.7.0.orig.tar.bz2; quiet meson setup b $MC --prefix=$P --libdir=lib --default-library=static --buildtype=release; quiet ninja -C b install; ok slirp ) || BAD="$BAD slirp"
[ -z "$BAD" ] || { echo "Failed:$BAD"; exit 1; }
# everything is static, so whoever links one of these needs what is behind it as well
for f in $P/lib/pkgconfig/*.pc; do python3 - $f <<'X'
import sys,re
p=sys.argv[1]; s=open(p).read()
for k in('Requires','Libs'):
    m=re.search(rf'^{k}\.private:(.*)$',s,re.M)
    if not m: continue
    s=s.replace(m.group(0)+'\n','').replace(m.group(0),'')
    s=re.sub(rf'^{k}:(.*)$',lambda q:q.group(0)+(', ' if k=='Requires' and q.group(1).strip() else ' ')+m.group(1).strip(),s,flags=re.M) if re.search(rf'^{k}:',s,re.M) else s.rstrip()+f'\n{k}:{m.group(1)}\n'
open(p,'w').write(s)
X
done
ls $P/lib/*.a $P/lib/pkgconfig
