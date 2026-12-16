#!/bin/sh
# build without make (the dev box has none): same flags as the Makefile
set -e
cd "$(dirname "$0")"
python3 tools/embed.py
mkdir -p bin
gcc -O2 -std=gnu11 -Wall -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -Wno-misleading-indentation -Wno-format-truncation -D_GNU_SOURCE -Isrc -Iengine -I/usr/include/libdrm src/shire.c engine/gl.c engine/input.c engine/audio.c -o bin/shire -lz -lEGL -lGLESv2 -lgbm -ldrm -lm -lpthread -ldl
