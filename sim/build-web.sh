#!/bin/sh
# Usage: ZIG=/path/to/zig sh build-web.sh /path/to/jansson-2.14/src
set -eu
src=${1:?Pass the Jansson 2.14 src directory}
mkdir -p out
sed -e 's/@json_inline@/inline/g' -e 's/@json_have_long_long@/1/g' \
    -e 's/@json_have_[a-z_]*@/0/g' "$src/jansson_config.h.in" > out/jansson_config.h
cat > out/jansson_private_config.h <<'EOF'
#define HAVE_STDINT_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_STRTOLL 1
#define HAVE_SNPRINTF 1
#define HAVE_VSNPRINTF 1
#define HAVE_STDARG_H 1
EOF
# Zig caches assembled objects without tracking .incbin dependencies.
# Include the atlas fingerprint in the compilation key.
atlas=$(cksum < ../assets/ui.bin)
"${ZIG:-zig}" cc -target wasm32-wasi -mexec-model=reactor -Os -flto -Wl,--strip-all -DT3DS_ATLAS_VERSION="${atlas%% *}" \
    -Iinclude -I.. -I../third_party/libvterm/include -Iout -I"$src" -DHAVE_CONFIG_H=1 -DT3DS_WEB=1 -std=gnu11 \
    -DT3DS_ASSETS_FROM_SIM runner.c ../third_party/qrcodegen/qrcodegen.c ../third_party/libvterm/src/*.c ../third_party/md4c/md4c.c ../src/assets.S "$src"/*.c -o out/t3ds.wasm
