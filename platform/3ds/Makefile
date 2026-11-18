# Driver for the 3DS build. Host code generation first, then the cross build.
#
#   make nmr-patch    apply the 3DS runtime patch series to lib/N64ModernRuntime (once)
#   make host-tools   build N64Recomp, RSPRecomp and file_to_c (once)
#   make decompress   the decompressed ROM the recompiler reads, from ROM=<your ROM>
#   make codegen      run the recompiler over the ROM and the patches
#   make patches      the patches alone (after editing patches/*.c)
#   make              configure + build the .3dsx
#   make cia          installable title (needs makerom + bannertool)
#   make deploy-azahar / run-azahar / hw N3DS_IP=...
#
#   make syms         maintainers only: rebuild TooieSyms/ from the decomp's ELF
#
# Needs DEVKITPRO (user-prefix installs are fine), clang with the MIPS target
# and ld.lld for the patches (PATCH_CC=... / LLD=... to name other ones), and
# the submodules: rt64-3ds (lib/rt64-3ds; RT64_3DS=... for a checkout
# elsewhere), the runtime, the decomp (headers for the patches, its ROM
# decompressor) and rt64 (rt64_extended_gbi.h and file_to_c only; its own
# submodules are not needed).
ROOT       := $(abspath ../..)
RT64_3DS   ?= $(ROOT)/lib/rt64-3ds
DECOMP     := $(ROOT)/lib/bt-decomp
BUILD      := $(ROOT)/build-3ds
HOST       := $(ROOT)/build-host
PATCH_CC   ?= clang
LLD        ?= ld.lld
TARGET     := Tooie3D
AZAHAR_SD  := $(HOME)/.var/app/org.azahar_emu.Azahar/data/azahar-emu/sdmc
APPDIR     := $(AZAHAR_SD)/3ds/Tooie3D

# The player's Banjo-Tooie (USA) ROM, big-endian .z64, and the decompressed
# image the recompiler reads (banjotooie.us.toml's rom_file_path). Only the
# code generation needs either; the 3DS reads the original ROM from the SD card.
ROM          ?= $(ROOT)/baserom.us.z64
DECOMPRESSED := $(ROOT)/banjotooie.decompressed.us.z64
ROM_SHA256          := 9ec37fba6890362eba86fb855697a9cff1519275531b172083a1a6a045483583
DECOMPRESSED_SHA256 := 8c9d316b2edca686ec8393ddf95d480a7dfd9879ef434dbcfc4ea3000f2ffe89

export DEVKITPRO ?= $(HOME)/devkitpro
export DEVKITARM ?= $(DEVKITPRO)/devkitARM

all: build

# The runtime needs a small patch series for the 3DS (kept in rt64-3ds so
# every game applies the same one). Idempotent.
nmr-patch:
	$(RT64_3DS)/nmr-patches/apply.sh $(ROOT)/lib/N64ModernRuntime

host-tools:
	cmake -S $(ROOT)/lib/N64ModernRuntime/N64Recomp -B $(HOST) -G Ninja -DCMAKE_BUILD_TYPE=Release
	cmake --build $(HOST) --target N64RecompCLI RSPRecomp -j
	g++ -std=c++17 -O2 -o $(HOST)/file_to_c $(ROOT)/lib/rt64/src/tools/file_to_c/file_to_c.cpp

# The decomp's own decompressor (lib/bt-decomp/tools/rom_decompressor.cpp,
# what its `make setup` runs), checked against the image it must give. It
# also writes each overlay's relocations (assets/overlays/*/relocs.bin, taken
# from the ROM) into the directory it runs in, so it runs in build-host.
$(DECOMPRESSED):
	echo "$(ROM_SHA256)  $(ROM)" | sha256sum -c --quiet
	$(MAKE) -C $(DECOMP)/tools rom_decompressor
	mkdir -p $(HOST)/decompress
	cd $(HOST)/decompress && $(DECOMP)/tools/rom_decompressor $(abspath $(ROM)) $@.tmp
	echo "$(DECOMPRESSED_SHA256)  $@.tmp" | sha256sum -c --quiet
	mv $@.tmp $@
decompress: $(DECOMPRESSED)

codegen: $(DECOMPRESSED)
	cd $(ROOT) && $(HOST)/N64Recomp banjotooie.us.toml
	cd $(ROOT) && $(HOST)/RSPRecomp n_aspMain.us.toml
	$(MAKE) patches

# The patches alone (after editing patches/*.c), recompiled with trace_mode
# on as the game's functions are (include/trace.h).
patches:
	cd $(ROOT)/patches && $(MAKE) clean && $(MAKE) CC=$(PATCH_CC) LD=$(LLD) PLATFORM_CPPFLAGS="-DTOOIE_3DS -I$(RT64_3DS)/include"
	cd $(ROOT) && $(HOST)/N64Recomp patches.toml
	$(HOST)/file_to_c $(ROOT)/patches/patches.bin tooie_patches_bin $(ROOT)/RecompiledPatches/patches_bin.c $(ROOT)/RecompiledPatches/patches_bin.h

# Maintainers only: TooieSyms/dump.toml and data_dump.toml are N64Recomp's
# --dump-context of the decomp's byte-matching ELF (every function with its
# size, every overlay's relocations), committed so that nobody else needs the
# decomp's toolchain. Rebuild them after moving lib/bt-decomp: this builds the
# decomp (its README: IDO 5.3, gcc 2.7.2 and the binutils it downloads, the
# mips-linux-gnu tools, its Python requirements), lists the overlays that
# load at run time (TooieSyms/overlays.us.txt, from overlays.us.toml's named
# entries) and dumps the ELF. Fedora's cross tools are mips64-linux-gnu-*:
# the shim names them as the decomp's Makefiles expect. Their ld knows only
# the n32 emulations, and an n32 link sorts each code section's relocations
# by address, which separates a HI16 from its LO16 (N64Recomp then stops at
# "Unpaired HI16") and reorders the overlay headers' relocation lists (the
# decomp's `make check` then fails). The o32 emulation, what Debian's
# mips-linux-gnu-ld uses, keeps the assembler's order, so the shim's ld asks
# for it. GCC 15 and newer default to C23, which rarezip's K&R declarations
# fail, hence its gnu11. The decomp build runs a Python process per C file:
# its -j is bounded, or the build can run the machine out of memory.
MIPS_PREFIX ?= $(if $(shell command -v mips-linux-gnu-gcc),mips-linux-gnu-,mips64-linux-gnu-)
SHIM        := $(HOST)/mips-shim
DECOMP_PY   := $(HOST)/decomp-venv/bin/python3
DECOMP_ELF  := $(DECOMP)/build/us/banjotooie_decompressed.elf
DECOMP_JOBS ?= $(shell nproc)
syms:
	echo "$(ROM_SHA256)  $(ROM)" | sha256sum -c --quiet
	mkdir -p $(SHIM)
	[ "$(MIPS_PREFIX)" = mips-linux-gnu- ] || for t in gcc cpp as ld ar objcopy strip; do \
	    flags=; [ $$t = ld ] && flags=' -m elf32btsmip'; \
	    printf '#!/bin/sh\nexec $(MIPS_PREFIX)%s%s "$$@"\n' $$t "$$flags" > $(SHIM)/.wrapper && chmod +x $(SHIM)/.wrapper && \
	    mv -f $(SHIM)/.wrapper $(SHIM)/mips-linux-gnu-$$t || exit 1; done
	[ -x $(DECOMP_PY) ] || python3 -m venv $(HOST)/decomp-venv
	$(DECOMP_PY) -m pip install -q -r $(DECOMP)/tools/requirements.txt -r $(DECOMP)/tools/splat/requirements.txt
	[ $(ROM) -ef $(DECOMP)/baserom.us.z64 ] || cp -f $(ROM) $(DECOMP)/baserom.us.z64
	$(MAKE) -C $(DECOMP)/tools/rarezip/gzip CC="gcc -std=gnu11"
	cd $(DECOMP) && PATH=$(SHIM):$$PATH $(MAKE) setup PYTHON3_BIN=$(DECOMP_PY)
	# The decomp's own check: the ELF's image must equal the decompressed ROM.
	cd $(DECOMP) && PATH=$(SHIM):$$PATH $(MAKE) -j$(DECOMP_JOBS) PYTHON3_BIN=$(DECOMP_PY) check
	# Line N is the game's overlay N + 1 (its syscall code): an empty slot is
	# a `*`, which N64Recomp's overlay_sections_by_index makes -1.
	awk -F'"' '/^empty *= *true/ { print "*" } /^name *=/ { print "." $$2 }' $(DECOMP)/overlays.us.toml > $(ROOT)/TooieSyms/overlays.us.txt
	cd $(ROOT)/TooieSyms && $(HOST)/N64Recomp elf.us.toml --dump-context

configure:
	cmake -S . -B $(BUILD) -G Ninja -DCMAKE_BUILD_TYPE=Release \
	    -DCMAKE_TOOLCHAIN_FILE=$(RT64_3DS)/cmake/devkitARM-3ds.cmake -DRT64_3DS_DIR=$(RT64_3DS)

build:
	@[ -f $(BUILD)/build.ninja ] || $(MAKE) configure
	cmake --build $(BUILD) -j
	@$(DEVKITARM)/bin/arm-none-eabi-size $(BUILD)/$(TARGET) | tail -1

deploy-azahar: build
	mkdir -p $(APPDIR)
	cp -f $(BUILD)/$(TARGET).3dsx $(APPDIR)/
	@[ -e $(AZAHAR_SD)/3ds/dspfirm.cdc ] || : > $(AZAHAR_SD)/3ds/dspfirm.cdc
	@echo "deployed to $(APPDIR) (the ROM goes there as BanjoTooie.z64)"

run-azahar: deploy-azahar
	flatpak run --env=QT_QPA_PLATFORM=xcb org.azahar_emu.Azahar -w $(APPDIR)/$(TARGET).3dsx

cia: build
	cmake --build $(BUILD) --target $(TARGET)_cia
	@ls -l $(BUILD)/$(TARGET).cia

hw: build
	$(DEVKITPRO)/tools/bin/3dslink -a $(N3DS_IP) -s $(BUILD)/$(TARGET).3dsx

clean:
	rm -rf $(BUILD)

.PHONY: all nmr-patch host-tools decompress codegen patches syms configure build cia deploy-azahar run-azahar hw clean
