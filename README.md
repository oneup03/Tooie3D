# Tooie3D

Banjo-Tooie for the Nintendo 3DS family, with stereoscopic 3D. It is a
static recompilation of the N64 game
([N64: Recompiled](https://github.com/N64Recomp/N64Recomp)), not an
emulator. A New 3DS or New 2DS XL is the target; an Old 3DS or 2DS runs it
too, at the game's 20 fps most of the time (see Performance). The renderer
and platform layer are [rt64-3ds](https://github.com/oneup03/rt64-3ds)
(`lib/rt64-3ds`).

**This repository and its releases do not contain game assets. You need
your own copy of the game to play or build it.**

This is a work in progress, tested in the Azahar emulator and played on New
3DS and Old 3DS consoles. What has changed is in [changelog.md](changelog.md).

## Installing

Download the latest build from the
[releases page](https://github.com/oneup03/Tooie3D/releases/tag/rolling):

- **CIA** (`Tooie3D-3ds.cia`): install it with FBI or another CIA
  installer, or scan the QR code below with FBI (Remote Install > Scan QR
  Code; the code stays the same for each new build). It appears on the HOME
  Menu as "Banjo Tooie 3D". On an Old 3DS or 2DS, use the CIA (see
  Performance).
- **.3dsx** (`Tooie3D-3ds-<commit>.zip`): extract it to the root of the SD
  card and start `3ds/Tooie3D/Tooie3D.3dsx` from the Homebrew Launcher.
- **.3dsx alone** (`Tooie3D.3dsx`): the same program without the zip. Put it
  in `sdmc:/3ds/Tooie3D/` (over the zip's copy, to update) or in
  `sdmc:/3ds/`: either way the game keeps its ROM, settings and save in
  `sdmc:/3ds/Tooie3D/`. Keep only one copy, or the Homebrew Launcher lists
  the game twice.

![QR code for FBI: the latest CIA](https://github.com/oneup03/Tooie3D/releases/download/rolling/Tooie3D-3ds-QR.png)

Both need your own ROM: the US version (NTSC-U 1.0) of Banjo-Tooie for the
N64, in big-endian `.z64` format, at `sdmc:/3ds/Tooie3D/BanjoTooie.z64`. The
game checks the ROM's hash at start: if it's another version or damaged, it
says so and leaves the file where it is.

Sound needs nothing more: the game brings its own DSP firmware, OpenDSP
(BSD 2-Clause, Copyright (c) 2026 Cellenseres; its licence is
`OpenDSP-LICENSE.txt` in the release zip), which also plays the game's
reverb. Should it fail to start, the game falls back to the console's own
firmware at `sdmc:/3ds/dspfirm.cdc`, without reverb: dump that once with
Luma3DS (the Rosalina menu, L + D-pad down + SELECT, then Miscellaneous
options > Dump DSP firmware).

On the SD card, once installed:

```
sdmc:/3ds/
  Tooie3D/
    Tooie3D.3dsx           the program (not needed with the CIA installed)
    BanjoTooie.z64         your ROM
    BanjoTooie-EU.z64      your European ROM, for the translations (optional, see Language)
    README.md              this file (from the release zip)
    OpenDSP-LICENSE.txt    OpenDSP's licence (from the release zip)
    settings.ini           the settings, written by the game
    saves/                 the save (BanjoTooie.bin) and its backup
    screenshots/           SELECT-hold screenshots
```

The save is the game's 2 KB EEPROM as it is. An emulator's `.eep` save of
the US game is the same: copy it to `saves/BanjoTooie.bin` to carry on
where you were.

## Controls

| 3DS | N64 |
|---|---|
| A / B | A / B |
| L | Z |
| R | R |
| START | START |
| X, D-pad up | C-Up |
| Y, D-pad down | C-Down |
| ZL, D-pad left | C-Left |
| ZR, D-pad right | C-Right |
| Circle Pad | analog stick |
| C-Stick (New 3DS) | the analog camera, and the aim in first person (Controls settings) |

These are the Banjo-Kazooie port's controls, as the two games share theirs.
START during the boot logos goes straight to the file select.

SELECT opens the settings on the touch screen (the D-pad chooses and
changes; SELECT closes them); changes are kept in `settings.ini`. The
Controls page maps each button (A, B, X, Y, L, R, ZL, ZR and the D-pad's
directions) to any N64 button, adds up to two N64 buttons on the touch
screen, sets the Circle Pad's and C-Stick's deadzones, and resets it all
with Reset controls. An Old 3DS, which has no C-Stick, ZL or ZR, leaves
their rows out.

### The camera

On a New 3DS, the Controls page's **Analog camera** sets what the C-Stick
does (an Old 3DS has the game's camera, on the C buttons):

- **Free** (the default) orbits the camera about Banjo, left and right, and
  tilts it, up and down (past the lowest tilt the view looks up, past the
  highest it pulls out), keeping it in front of walls and fading Banjo when
  it comes close, after Banjo Re-Tooie's. Holding R brings the game's
  camera back behind Banjo, and so does first person.
- **Turn** turns the camera as far as the C-Stick is pushed, in place of
  C-Left and C-Right, after the Scurvy Dog port's.
- **Off** leaves the C-Stick to the C buttons.

With Free or Turn the C-Stick aims in first person, pressing no C buttons
then (X leaves first person, as C-Up does), and its up and down still press
C-Up and C-Down where the camera doesn't use them. **C-Stick up** is off by
default, so the C-Stick doesn't enter first person (X and D-pad up still
press C-Up). **Invert 3rd-person camera** turns the camera the other way,
left and right, up and down, or both; **Invert 1st-person aim** does the
same for first person's aim, from either stick (up and down by default).

### Aiming

Egg Aim's crosshair doesn't spring back to the middle as the stick is let
go, as the game's does:

- On the ground the crosshair stays in the middle and the Circle Pad (or the
  C-Stick) turns the view, as first person's look does, inverted as Invert
  1st-person aim says.
- Where the camera is held still (the Saucer of Peril, the Code Chamber) the
  stick moves the crosshair, which stays where it is left.
- Where the view follows the player (flying, swimming, the submarine,
  Balloon Burst) the stick steers and the gyro moves the crosshair, which
  steering brings back to the middle.

A shot leaves the crosshair where it is. **Gyro aim** (200% by default,
Off at 0) aims by turning the console, by that much of its turn: first
person's look and Egg Aim's view on the ground, and the crosshair where the
view follows the player or is held still. The gyro follows the console
whatever the invert rows say.

**Breegull Blaster:** **Strafe** (the default) has the Circle Pad walk and
strafe while the C-Stick (or the C buttons) turns and looks. On an Old
3DS, which has no C-Stick, the face buttons turn (Y, A) and look (X, B)
there, with A and B moved to the D-pad's up and down and to two buttons on
the touch screen. **Original** is the game's: the stick turns, C-Left and
C-Right strafe. Holding R to aim the crosshair is the game's either way.

### The HUD

The HUD's counters are on the touch screen by default, over the gold
jiggy-puzzle background of the Banjo-Kazooie port, leaving the top screen to
the game; the Game page's **HUD** row puts them back on the top screen. On
the touch screen the honeycombs are at the top with the air across beside
them, and the other counters line up in two columns on the left: the notes,
jiggies and feathers, then the eggs. The right half is left to the touch
buttons. The pause screen's counters (honeycombs, notes, jiggies, the eggs
and feathers whose moves are learned) stay up through play instead of
sliding away after a few seconds, each in a place of its own, and the
counters that pop up (a jinjo, a Glowbo) show below the others. Timers, the
pause menu, dialogue, Egg Aim's crosshair and the transitions stay on the
top screen.

### The Game page

| Setting | What it does |
|---|---|
| Text speed | Normal (the default), twice, four times, or a page at once, for the dialogue boxes. |
| Draw distance | How far away models and objects are drawn, in percent of the game's (Game, the game's own, on a New 3DS; 60% on an Old 3DS). |
| Level cut-off | The level's own scenery, which the game draws however far away it is, stops at this distance ahead of the camera, the world fading into the sky before that edge (Off on a New 3DS; 4000 on an Old 3DS). |
| Frame rate | Game (the default): the game's own frames. 60 interp.: frames drawn in between (see Performance). |
| Audio | How the sound shares the processor with the game (see Performance), or Off. |
| HUD | Touch screen (the default) or Top screen. |
| Performance monitor | Off by default: on, the frame rate and the cores' load on the touch screen, over the HUD. |
| Top screen brightness, Bottom screen brightness | Each screen's brightness. |
| Hold SELECT | What holding SELECT saves: a screenshot (the default), or a frame capture for reporting a glitch. |

Holding SELECT for a second saves a screenshot to
`sdmc:/3ds/Tooie3D/screenshots/`: both eyes when 3D is on, and the touch
screen, as BMPs. They are numbered on from the last one there, so a new one
never replaces an old one.

HOME (or POWER) doesn't leave for the HOME Menu while the game runs: it
pauses the game and asks on the touch screen first, X to quit and B to go
back to the game.

## Stereo 3D

The console's 3D slider turns the 3D on and sets how strong it is; with the
slider down the game draws one image. The world sits behind the screen, the
sky at infinity, and the HUD, text and menus on the screen's plane; the game
draws the full width of the 5:3 screen. The settings' 3D page tunes it:

| Setting | What it does |
|---|---|
| 3D depth | The separation between the eyes at the top of the slider (default 50). Raise it for more depth, lower it if the image is hard to focus. |
| Convergence | How far into the scene the screen's plane sits (default 10.0): things nearer than it come out of the screen, things beyond it go in. |
| HUD depth | Where the HUD, menus and text sit (50 is on the screen's plane; higher brings them out of the screen, lower pushes them in). |
| Gun convergence | Where the Breegull Blaster's gun (Kazooie) sits in depth (1.1 by default; higher brings it further out of the screen). |
| Aiming eye | Both (the default), Left or Right. While aiming (Egg Aim or the Breegull Blaster), Left or Right shows that eye the picture as the N64 drew it, the other eye taking all of the 3D's shift, so the crosshair, Kazooie and the eggs she fires line up in that eye as in the game. The Breegull Blaster fires from the camera, so with both eyes shifted its eggs line up in neither. |
| Auto convergence | On by default: when something comes close to the camera (a wall, Banjo in a close-up, a cutscene's speaker), the screen's plane moves nearer so it doesn't pop out too far. Convergence stays the farthest it goes. |
| Comfort target | How far out of the screen Auto convergence lets near things come (0 by default; higher for more pop-out, lower to keep everything behind the screen). |
| Ghost reduction: contrast, Ghost black floor | Ease ghosting (a faint double image of high-contrast edges on some screens) by softening contrast and lifting blacks. Off by default (100% and 0%). |

Egg Aim's crosshair sits at the depth of whatever it is aimed at.

## Performance

The game itself runs at 30 or 20 frames a second, depending on the scene.

**New 3DS / New 2DS XL:** the game's own frame rate by default. The Game
page's Frame rate: **60 interp.** draws interpolated frames between the
game's own, one at 30 and two at 20 (the camera's cuts are not blended);
the heaviest scenes drop back toward the game's rate. The whole 32 MB ROM is
held in memory.

**Old 3DS / 2DS:** holds the game's 20 fps about 90% of the time and its 30
fps about a third of it, with the shorter distances an Old 3DS starts at
(Draw distance 60% and Level cut-off 4000, on the Game page). Install the
CIA rather than running the .3dsx: the CIA asks an Old 3DS for 80 MB, enough
to hold the ROM in memory, and the console restarts when you quit. The
.3dsx gets only the Homebrew Launcher's 64 MB, so it reads the ROM from the
SD card as it needs it, and loads take longer. Leave Frame rate at Game
there: an Old 3DS can't afford the frames in between. While the
game runs, an Old 3DS's wireless is off and its background network services
(StreetPass, SpotPass, eShop, friends) are paused; both come back when you
quit.

The Game page's **Audio** row sets how the sound shares the processor with
the game. High priority, the New 3DS's default, interrupts the game whenever
the sound is about to run short. Low priority, the Old 3DS's default, never
interrupts it, which leaves the game a little more time, but in busy scenes
the music can run a little slow or crackle.

To make it run on the 3DS, this build keeps the game's own culling on,
widened to the wider screen. The HUD on the touch screen costs a little to
draw: setting the Game page's HUD row to Top screen may run a little
better.

## Mods

The settings' Mods page holds the game's options and cheats, the game as
it was by default, all kept in `settings.ini`:

| Setting | What it does |
|---|---|
| Language | English, French, German or Spanish (see Language). |
| Warp to | Spiral Mountain, the Isle o' Hags' areas or a world's entrance. It warps once the menu is closed, while Banjo is in a level. |
| Talon Trot | Toggle keeps the trot going after Z (the L button) is let go, until Z is pressed again. Hold (the default) is the game's. |
| Quiet Talon Trot | Leaves out Kazooie's squawk on every step of the trot and of the Wading Boots. |
| Infinite eggs, feathers, Glowbos, ice keys | Each stays full. |
| All moves learned | Every move, while the row is on; the save keeps the moves it has. |
| Stop 'n' Swop eggs | The blue and pink eggs from Banjo-Kazooie's Stop 'n' Swop, as if collected. Turning the row off takes back only what it gave. |
| Cheato: (each code) | Each of the Code Chamber's Cheato codes, as if typed there. Turning a row off undoes only what it turned on. |

The cheats and the quality-of-life options follow Banjo Re-Tooie's, the
Talon Trot toggle the Scurvy Dog port's, and Quiet Talon Trot PunishedBigs'
mod for Banjo-Kazooie.

### Language

**Language** shows the game's text (dialogue, menus, signs, level names) in
Rare's own French, German or Spanish. Those translations are read from your
own European (PAL) Banjo-Tooie, which goes in the same folder as the US one
under any name ending in `.z64`, `.v64` or `.n64`, for example
`sdmc:/3ds/Tooie3D/BanjoTooie-EU.z64`. The US ROM is still the game: only
the European ROM's text and its title lettering (with the accented
capitals) are read, and each translated line goes where its English line is
in the US game (Europe's credits and some of its menus are ordered
differently). Without a European ROM the row's languages say *No EU ROM*.

A new language shows from the next time the game loads the text: the next
conversation, menu or area. The title lettering (the pause menu, level
names) takes its accents from the European ROM's lettering, which the game
loads once a game is started: chosen in a game, the accented capitals show
as plain ones until the next start.

## AI use

The 3DS port, including this repository's code and documentation and the
rt64-3ds renderer it uses, was written with the help of AI tools (Claude),
under the developer's direction and with their testing on real consoles.

## Building

Building is not needed to play: the releases (which hold no game assets)
are on the [releases page](https://github.com/oneup03/Tooie3D/releases/tag/rolling).
[BUILDING.md](BUILDING.md) has the steps. In short, with devkitPro's
`3ds-dev`, clang with the MIPS target and `ld.lld`, CMake and Ninja, and your
ROM at `baserom.us.z64` in the repository's root:

```sh
make -C platform/3ds nmr-patch host-tools   # once: runtime patch series, recompiler
make -C platform/3ds codegen                # recompile the ROM and the patches
make -C platform/3ds cia                    # build-3ds/Tooie3D.3dsx and .cia
```

The `build-3ds` job in `.github/workflows/release.yml` runs the same steps
in devkitPro's container.

## Projects used and referenced

- [N64: Recompiled](https://github.com/N64Recomp/N64Recomp) and
  [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime) for the
  static recompilation and the runtime
- [rt64-3ds](https://github.com/oneup03/rt64-3ds) for the 3DS renderer,
  stereo 3D, sound and platform layer, and [RT64](https://github.com/rt64/rt64)
  for its extended GBI
- The [Banjo-Tooie decompilation](https://github.com/Mr-Wiseguy/banjo-tooie)
  for the game's symbols and headers, used to write the patches
- [Banjo Re-Tooie](https://github.com/Locme/Banjo-ReTooie) for the free
  camera, the cheats and quality-of-life options, and the icon
- [Banjo-Tooie: Scurvy Dog Port](https://github.com/some-scurvy-dog/banjo-tooie-scurvy-dog-port)
  for the Turn camera, the Talon Trot toggle and the frame interpolation's
  approach
- [BanjoRecomp3D](https://github.com/oneup03/BanjoRecomp3D), the
  Banjo-Kazooie port, for the controls, the HUD's background and the
  banner's jiggy
- [Donkey-Kong-64-3D](https://github.com/oneup03/Donkey-Kong-64-3D) for gyro
  aiming
- OpenDSP (Cellenseres) for the DSP firmware
