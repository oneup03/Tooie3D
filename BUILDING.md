# Building Tooie3D

Tooie3D builds for the Nintendo 3DS only. You need your own Banjo-Tooie
(USA) ROM: the build recompiles its code, and nothing generated from it is
in this repository. The 3DS also needs the ROM to run (see
[platform/3ds/README.md](platform/3ds/README.md)).

## 1. Get the source

The submodules are fetched one by one: `lib/rt64` is there for two files
(`rt64_extended_gbi.h` and `file_to_c`), and its own submodules (the desktop
renderer's, DXC among them) are never needed.

```bash
git clone https://github.com/<owner>/Tooie3D.git
cd Tooie3D
git submodule update --init --recursive lib/N64ModernRuntime lib/rt64-3ds lib/bt-decomp
git submodule update --init lib/rt64
```

## 2. Install the tools

- **devkitPro** with the `3ds-dev` group (devkitARM, libctru, citro3d,
  picasso, 3dstools). Export `DEVKITPRO` and `DEVKITARM`.
- **clang** with the MIPS target and **ld.lld** (the patches), **cmake**,
  **ninja**, a C++ compiler, and the **zlib** and **fmt** development
  packages (the decomp's ROM decompressor).
  - Fedora: `sudo dnf install clang lld cmake ninja-build gcc-c++ zlib-ng-compat-devel fmt-devel`
  - Debian/Ubuntu: `sudo apt-get install clang lld cmake ninja-build g++ zlib1g-dev libfmt-dev`
- For a CIA: **makerom** (3DSGuy/Project_CTR) and **bannertool**
  (carstene1ns/3ds-bannertool) on the `PATH`.

## 3. Build

Copy your ROM to `baserom.us.z64` in the repository's root (it is ignored by
git), then from `platform/3ds/`:

```bash
make nmr-patch     # rt64-3ds's patch series on lib/N64ModernRuntime (once)
make host-tools    # N64Recomp, RSPRecomp and file_to_c (once)
make codegen       # decompress the ROM, recompile the game and the patches
make               # Tooie3D.3dsx in build-3ds/
make cia           # Tooie3D.cia in build-3ds/ (needs makerom and bannertool)
```

`make codegen` checks your ROM's SHA-256
(`9ec37fba6890362eba86fb855697a9cff1519275531b172083a1a6a045483583`, the
NTSC-U 1.0 big-endian dump), decompresses it with the decomp's own
`rom_decompressor` into `banjotooie.decompressed.us.z64` and checks that
image's hash too. A ROM somewhere else: `make codegen ROM=/path/to/rom.z64`.

Run `make nmr-patch` again after any `git submodule update`: it puts the
runtime back on its upstream commit, without rt64-3ds's patches.

`make deploy-azahar` copies the `.3dsx` to Azahar's virtual SD card and
`make run-azahar` starts it there; `make hw N3DS_IP=<ip>` sends it to a
console running the Homebrew Launcher.

## What is committed, and what is not

Committed, as in the other N64 recompilations:

- `banjotooie.us.toml`: the recompiler's configuration (the hooks, the
  instruction edits, the functions it leaves out or adds);
- `TooieSyms/`: the game's function and data symbols with each overlay's
  relocations, N64Recomp's `--dump-context` of the decomp's ELF;
- `n_aspMain.us.toml`: the audio microcode's recompiler configuration;
- `patches/`: the game patches, C compiled for the N64 and recompiled.

Never committed: the ROMs, the recompiled code (`RecompiledFuncs/`,
`RecompiledPatches/`, `rsp/n_aspMain.cpp`), anything captured from the
running game.

## Rebuilding TooieSyms (maintainers)

Only after moving `lib/bt-decomp` to another commit. `make syms` builds the
decomp (its own toolchain: IDO 5.3, gcc 2.7.2 and binutils that its setup
downloads, the `mips-linux-gnu` binutils and gcc, and its Python
requirements in `build-host/decomp-venv`), lists the overlays that load at
run time in `TooieSyms/overlays.us.txt` and writes `TooieSyms/dump.toml` and
`TooieSyms/data_dump.toml` with N64Recomp's `--dump-context`.

- Fedora names its cross tools `mips64-linux-gnu-*`
  (`sudo dnf install gcc-mips64-linux-gnu binutils-mips64-linux-gnu`); `make
  syms` points the `mips-linux-gnu-*` names the decomp expects at them.
- The decomp also needs `wget`, Python 3 with `venv`, and a C++20 compiler.
