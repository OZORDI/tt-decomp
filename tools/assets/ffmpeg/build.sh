#!/bin/sh
# build.sh: makes the small part of FFmpeg that the game needs, as static libraries.
#
#     tools/assets/ffmpeg/build.sh macos|ios [FOLDER]        default: build_ffmpeg/macos or build_ffmpeg/ios
#
# The decoders of XMA play the sounds, on both systems. Those of Bink are only for the installer, which turns the movies into a
# format that the system can play. Nothing else is in it: no encoder, no network, no program. It stays under the LGPL 2.1;
# LICENSES/FFmpeg-LGPL-2.1.txt says how to exchange it. CMakeLists.txt uses the folder if it is there.
set -eu
PATH=/usr/bin:/bin:$PATH       # its makefile needs the system's own rm

VERSION=8.1.4
DIGEST=8155bdaf6640bfcec206d543a152832d1737a225eb64edf7d9e4f912f0f04bac

kind=${1:-}
root=$(cd "$(dirname "$0")/../../.." && pwd)
case $kind in
    macos) sdk=macosx; target=arm64-apple-macos14.0 ;;
    ios) sdk=iphoneos; target=arm64-apple-ios17.0 ;;
    *) echo "usage: $0 macos|ios [FOLDER]" >&2; exit 2 ;;
esac
output=${2:-$root/build_ffmpeg/$kind}
work=$root/build_ffmpeg/work
archive=$work/ffmpeg-$VERSION.tar.xz
source=$work/ffmpeg-$VERSION

mkdir -p "$work" "$output"
if [ ! -f "$archive" ]; then
    curl -fL -o "$archive.new" "https://ffmpeg.org/releases/ffmpeg-$VERSION.tar.xz"
    mv "$archive.new" "$archive"
fi
if [ "$(shasum -a 256 "$archive" | cut -d ' ' -f 1)" != "$DIGEST" ]; then
    echo "$archive is not the file that was expected" >&2
    exit 1
fi
[ -d "$source" ] || tar -xJf "$archive" -C "$work"

mkdir -p "$work/$kind"
cd "$work/$kind"
flags="-target $target -isysroot $(xcrun --sdk $sdk --show-sdk-path)"
"$source/configure" --prefix="$output" --enable-cross-compile --target-os=darwin --arch=arm64 \
    --cc="xcrun --sdk $sdk clang" --extra-cflags="$flags" --extra-ldflags="$flags" \
    --disable-everything --disable-autodetect --disable-programs --disable-doc --disable-network --disable-debug \
    --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample --enable-static --disable-shared --enable-pic \
    --enable-decoder=xma1,xma2,bink,binkaudio_dct,binkaudio_rdft --enable-demuxer=bink
make -j"$(sysctl -n hw.ncpu)" >/dev/null
make install >/dev/null
ls -l "$output/lib"
