# Tooie3D on the Nintendo 3DS

Banjo-Tooie recompiled for the Nintendo 3DS family, with stereoscopic 3D.
A New 3DS or New 2DS XL is the target; an Old 3DS or 2DS is best-effort.
The renderer and platform layer are
[rt64-3ds](https://github.com/oneup03/rt64-3ds) (`lib/rt64-3ds`).

**Status: bring-up.** In the Azahar emulator the game plays through its
new-game intro into Spiral Mountain, with its pause menu, dialogue and
first-person view; it has not been tried on a console yet. Stereo 3D puts
the world behind the screen, the sky at infinity and the 2D (HUD, text,
menus) on the screen's plane, and the game draws the full width of the
5:3 screen. The game's sound plays on the DSP. "60 interp." draws
in-between frames: the camera and the models are tagged (a camera's cuts
are not blended; each bone is paired with itself); not the default until
it has been measured on a console. There is no HUD placement on the touch
screen or Old 3DS tuning yet.

## Installing

- **CIA** (`Tooie3D-3ds.cia`): install it with FBI or another CIA
  installer, or scan the release's QR code with FBI (Remote Install > Scan
  QR Code).
- **.3dsx** (`Tooie3D-3ds-<commit>.zip`): extract it to the root of the SD
  card and start `3ds/Tooie3D/Tooie3D.3dsx` from the Homebrew Launcher.

Both need your own ROM: the US version (NTSC-U 1.0) of Banjo-Tooie for the
N64, in big-endian `.z64` format, at `sdmc:/3ds/Tooie3D/BanjoTooie.z64`. The
game checks the ROM's hash at start: copy it rather than move it.

Sound needs nothing more: the game brings its own DSP firmware, OpenDSP
(BSD 2-Clause, Copyright (c) 2026 Cellenseres; its licence is
`OpenDSP-LICENSE.txt` in the release zip). Should it fail to start, the game
falls back to the console's own firmware at `sdmc:/3ds/dspfirm.cdc`: dump
that once with Luma3DS (the Rosalina menu, L + D-pad down + SELECT, then
Miscellaneous options > Dump DSP firmware).

## Options

SELECT opens the settings menu on the touch screen (the D-pad chooses and
changes; SELECT closes it). Besides the 3D, controls and frame rate, the game
has its own rows:

- **Game page:** *Skip logos with START* (on: START during the boot logos goes
  straight to the file select), *Text speed* (twice, four times or a page at
  once, for the dialogue boxes), *Level transitions* (fast or instant wipes
  between areas) and *Warp to* (Spiral Mountain, the Isle o' Hags' areas or a
  world's entrance; it warps once the menu is closed, while Banjo is in a
  level), and *Language* (below).
- **Controls page:** *Talon Trot*: *Press Z again* keeps the trot going after
  Z (the L button) is let go, until Z is pressed again.
- **Mods page, the cheats:** infinite eggs, feathers, Glowbos and ice keys;
  all moves learned (the save keeps its own); the Stop 'n' Swop eggs; and each
  of the Code Chamber's Cheato codes, as if typed there (turning a row off
  undoes only what it turned on).

The cheats and quality-of-life options follow Banjo Re-Tooie's, the Talon
Trot toggle the Scurvy Dog port's.

### Language

*Language* on the Game page shows the game's text (dialogue, menus, signs,
level names) in Rare's own French, German or Spanish. Those translations are
read from your own European (PAL) Banjo-Tooie, which goes in the same folder
as the US one under any name ending in `.z64`, `.v64` or `.n64`, for example
`sdmc:/3ds/Tooie3D/BanjoTooie-EU.z64`. The US ROM is still the game: only the
European ROM's text and its title lettering (with the accented capitals) are
read. Without a European ROM the row's languages say *No EU ROM*. A new
language shows from the next time the game loads the text: the next
conversation, menu or area. The title lettering (the pause menu, level names)
takes its accents from the European ROM's lettering, which the game loads once
a game is started: chosen in a game, the accented capitals show as plain ones
until the next start.

## AI use

The port's code is written with AI assistance (Claude), directed and tested
by the project's owner.

## Building

See [BUILDING.md](../../BUILDING.md).
