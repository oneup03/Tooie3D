# Tooie3D on the Nintendo 3DS

Banjo-Tooie recompiled for the Nintendo 3DS family, with stereoscopic 3D.
A New 3DS or New 2DS XL is the target; an Old 3DS or 2DS is best-effort.
The renderer and platform layer are
[rt64-3ds](https://github.com/oneup03/rt64-3ds) (`lib/rt64-3ds`).

**Status: bring-up.** In the Azahar emulator the game plays through its
new-game intro into Spiral Mountain, with its pause menu, dialogue and
first-person view, and it has been played on New 3DS and Old 3DS consoles.
Stereo 3D puts
the world behind the screen, the sky at infinity and the 2D (HUD, text,
menus) on the screen's plane, and the game draws the full width of the
5:3 screen. The game's sound plays on the DSP. "60 interp." on the
Frame rate row draws in-between frames: the camera and the models are
tagged (a camera's cuts are not blended; each bone is paired with itself). The HUD's counters are on the touch
screen (below). On an Old 3DS the CIA holds the ROM in memory (the .3dsx
reads it from the SD card as it goes) and the game starts with shorter draw
distances (the Game page, below); there it holds the game's 20 fps most of
the time and its 30 fps about a third of it.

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

START during the boot logos goes straight to the file select.

SELECT opens the settings menu on the touch screen (the D-pad chooses and
changes; SELECT closes it). Besides the 3D, controls and frame rate, the game
has its own rows:

- **Game page:** *Text speed* (twice, four times or a page at once, for the
  dialogue boxes). For speed: *Draw distance*
  (how far away models and objects are drawn, in percent of the game's) and
  *Level cut-off* (the level's own scenery, which the game draws however far
  away it is, stops at this distance ahead of the camera, the world fading
  into the sky before that edge). A New 3DS starts at the game's own for
  both; an Old 3DS at 60% and 4000.
- **Controls page, the camera** (the C-Stick's, so a New 3DS's): *Analog
  camera*: *Turn* turns the camera as far as the C-Stick is pushed, in place
  of C-Left and C-Right, after the Scurvy Dog port's; *Free* (the default)
  orbits the camera about Banjo, left and right, and tilts it, up and
  down (past the lowest tilt the view looks up, past the highest it pulls
  out), keeping it in front of walls and fading Banjo when it comes close,
  after Banjo Re-Tooie's; holding R brings the game's camera back behind
  Banjo, and so does first person.
  Either way the C-Stick aims in first person, pressing no C buttons then
  (X leaves first person, as C-Up does), and its up and down still press
  C-Up and C-Down where the camera doesn't use them; *Off* leaves the
  C-Stick to the C buttons. *Invert 3rd-person camera* turns it the other
  way, left and right, up and down (the free camera's), or both; *Invert
  1st-person aim* likewise for first person's aim, from either stick (up and
  down by default). The C-Stick's dead zone is the *C-Stick deadzone* row's,
  and *C-Stick up* is off by default (X and D-pad up still press C-Up).
- **Controls page, aiming.** Egg Aim's crosshair doesn't spring back to the
  middle as the stick is let go, as the game's does: on the ground the
  crosshair stays in the middle and the Circle Pad (or the C-Stick) turns
  the view, as first person's look does, inverted as *Invert 1st-person aim*
  says; where the camera is held still (the Saucer of Peril, the Code
  Chamber) the stick moves the crosshair, which stays where it is left; and
  where the view follows the player (flying, swimming, the submarine, Balloon
  Burst) the stick steers and the gyro moves the crosshair, which steering
  brings back to the middle. A shot leaves the crosshair where it is. *Gyro aim*
  (200% by default, *Off* at 0) aims by turning the console, by that much of
  its turn: first person's look and Egg Aim's view on the ground, and the
  crosshair where the view follows the player or is held still. The gyro
  follows the console whatever the invert rows say.
  *Breegull Blaster*: *Strafe* (the default) has the Circle Pad walk and
  strafe while the C-Stick (or the C buttons) turns and looks; on an Old
  3DS, which has no C-Stick, the face buttons turn (Y, A) and look (X, B)
  there, with A and B moved to the D-pad's up and down and to two buttons on
  the touch screen. *Original* is the game's: the stick turns, C-Left and
  C-Right strafe. Holding R to aim the crosshair is the game's either way.
- **3D page:** *Gun convergence* places the Breegull Blaster's gun in depth
  (1.1 by default; higher brings it further out of the screen). *Aiming eye*
  (*Both* by default): while aiming (a crosshair or the Breegull Blaster),
  *Left* or *Right* shows that eye the picture as the N64 drew it, the other
  eye taking all of the 3D's shift, so the crosshair, Kazooie and the eggs
  she fires line up in that eye as in the game (the Breegull Blaster fires
  from the camera, so with both eyes shifted the eggs line up in neither).
- **Mods page:** first *Language* (below), then *Warp to* (Spiral Mountain,
  the Isle o' Hags' areas or a world's entrance; it warps once the menu is closed, while Banjo is in a
  level), then the Talon Trot: *Talon Trot*: *Toggle* keeps the trot going
  after Z (the L button) is let go, until Z is pressed again (*Hold*: the
  game's);
  *Quiet Talon Trot* leaves out Kazooie's squawk on every step of the trot
  and of the Wading Boots. Then the cheats:
  infinite eggs, feathers, Glowbos and ice keys;
  all moves learned (the save keeps its own); the Stop 'n' Swop eggs; and each
  of the Code Chamber's Cheato codes, as if typed there (turning a row off
  undoes only what it turned on).

The cheats and quality-of-life options follow Banjo Re-Tooie's, the Talon
Trot toggle the Scurvy Dog port's, and Quiet Talon Trot PunishedBigs' mod
for Banjo-Kazooie.

### The HUD

The HUD's counters are on the touch screen by default, over the gold
jiggy-puzzle background of the Banjo-Kazooie port, leaving the top screen to
the game; the Game page's *HUD* row puts them back on the top screen. On the
touch screen the honeycombs are at the top with the air across beside them,
and the other counters line up in two columns on the left: the notes,
jiggies and feathers, then the eggs. The right half is left to the touch
buttons (the Controls page's *Touch button* rows). The pause screen's
counters (honeycombs, notes, jiggies, the eggs and feathers whose moves are
learned) stay up through play instead of sliding away after a few seconds,
each in a place of its own: a gold feather no longer shows in the red
feathers' place nor a jinjo in the jiggies', and the counters that pop up
(a jinjo, a Glowbo) show below the others. Timers, the pause menu, dialogue, the egg aim and the transitions stay
on the top screen.

### Language

*Language* on the Mods page shows the game's text (dialogue, menus, signs,
level names) in Rare's own French, German or Spanish. Those translations are
read from your own European (PAL) Banjo-Tooie, which goes in the same folder
as the US one under any name ending in `.z64`, `.v64` or `.n64`, for example
`sdmc:/3ds/Tooie3D/BanjoTooie-EU.z64`. The US ROM is still the game: only the
European ROM's text and its title lettering (with the accented capitals) are
read, and each translated line goes where its English line is in the US game
(Europe's credits and some of its menus are ordered differently). Without a European ROM the row's languages say *No EU ROM*. A new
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
