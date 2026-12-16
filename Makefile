# The Shire - Modern Game Studio
# Build natively on the Raspberry Pi 5:  make        (or: make run / make shot / make assets)
# Needs: libgbm-dev libegl-dev libgles-dev libdrm-dev zlib1g-dev  (and python3 to embed the shaders)
CC      ?= gcc
ARCH    := $(shell uname -m)
ifeq ($(ARCH),aarch64)
  CPUFLAGS := -mcpu=cortex-a76
else
  CPUFLAGS := -march=native
endif
CFLAGS  ?= -O2 -pipe $(CPUFLAGS) -std=gnu11 -D_GNU_SOURCE -Wall -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -Wno-misleading-indentation -Wno-format-truncation
INC     := -Isrc -Iengine -I/usr/include/libdrm
LIBS    := -lz -lEGL -lGLESv2 -lgbm -ldrm -lm -lpthread -ldl
ENGINE  := engine/gl.c engine/input.c engine/audio.c
SHADERS := $(wildcard shaders/*)

all: bin/shire

# GLSL files are embedded into a C header so the binary needs no shader files at run time.
src/by_shaders.h: $(SHADERS) tools/embed.py
	python3 tools/embed.py

bin/shire: src/*.c src/*.h $(ENGINE) engine/*.h src/by_shaders.h
	@mkdir -p bin
	$(CC) $(CFLAGS) $(INC) src/shire.c $(ENGINE) -o $@ $(LIBS)
	@strip --strip-unneeded $@ 2>/dev/null || true

# The prebaked assets/shire.pak and assets/font.bin are committed. Rebuild them only to change the art
# (needs python3 with numpy and Pillow).
assets:
	python3 tools/genassets.py

run: all
	tools/play.sh shire

shot: all
	@mkdir -p shots
	SH_SCENE=1 bin/shire --headless --seconds 3 --shot shots/shire.ppm --shot-frame 90

size: all
	@ls -l bin/shire assets/shire.pak assets/font.bin | awk '{print $$5, $$9}'
	@cat src/*.c src/by_core.h shaders/* | wc -c | awk '{print $$1, "bytes of source (excluding engine)"}'

clean:
	rm -f bin/shire

.PHONY: all assets run shot size clean
