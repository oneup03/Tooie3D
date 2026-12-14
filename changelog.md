# Changelog

## December 14, 2026

### New

- 2D at 800 px on the 3D page: with the 3D slider down, the top screen shows the game at 800x240, twice the detail across. Raising the slider switches back to 3D. Screenshots taken in it are 800x480. Not on the original 2DS, whose screen can't.
- 3D depth now goes up to 300%.
- Stop 'n' Swop works: the blue and pink mystery eggs and the Ice Key you've collected in Banjo-Kazooie for the 3DS are yours here too, read from its save when the game starts. It replaces the Stop 'n' Swop eggs setting on the Mods page.
- A Models setting on the Game page: Low plays with the simpler Banjo and Kazooie from multiplayer, about half the triangles. It's on Low by default on an Old 3DS or 2DS.
- R now brings the camera behind Banjo as soon as you press it, instead of after a hold. In third person, eggs are switched with a new Switch eggs button on the touch screen; in first person, with R as before. The new Tap R setting on the Controls page puts it back to the game's own.
- The game finds your ROM for you: if `BanjoTooie.z64` is missing, it looks for the ROM under any name in the game's folder, `sdmc:/3ds/` and the SD card's root, and moves it into place. .v64 and .n64 ROMs are converted.
- If the ROM won't work, the touch screen says why: another version, the European ROM (which is only for the translations), an archive that needs extracting, or a damaged or patched file.

### Removed

- Infinite eggs and Infinite feathers, which Cheato: NESTKING does, and Infinite ice keys, now that the Ice Key comes from Banjo-Kazooie.

### Fixed

- The game freezing for good now and then, most of all on an Old 3DS: the picture stopped while the sound and the settings went on.
- Cheato: NESTKING, EGGS and FEATHERS on the Mods page doing nothing until the game's own Cheato menu was used.
- The dark backgrounds behind the collection totals and some dialogue disappearing with Draw distance lowered, as it is by default on an Old 3DS. Draw distance now applies to the world alone, not to menus and dialogue.
- In 3D, pieces of the level missing at one eye's edge, most of all at a high 3D depth.
- Underwater, the view jumping for an instant when the game ran slow.
- Grey specks on the edges of some letters in dialogue and menus.
- With 60 interp., Banjo's limbs glitching for an instant when the game changed between his near and far models.
- A language picked during a game no longer leaves the big lettering without its accents until a restart.
- Pauses while the game read French, German or Spanish text from a slow SD card: with a language on, all of its text is read into memory when the game starts.
- The game freezing for several seconds at a save when the SD card is slow.
- The screens' brightness goes back to the system's level when you quit, if you'd set it in the game.

## November 28, 2026

The first release.

### New

- Banjo-Tooie on the 3DS, recompiled from your own US ROM, with stereoscopic 3D: the world behind the screen, the sky at infinity, and the HUD, text and menus on the screen's plane. The game fills the 3DS's wider screen.
- The 3D page sets the depth and convergence, with auto convergence for close-ups, the HUD's depth, and ghost reduction.
- Sound works out of the box, the game's reverb included: no need to dump your DSP firmware.
- A locked 30 fps on a New 3DS by default. 60 interp. on the Game page's Frame rate row draws frames in between the game's own, for up to 60 fps; lower Draw distance and Level cut-off to hold 60 consistently.
- The HUD on the touch screen by default, so the top screen is all game: the pause screen's counters stay up while you play, each in a place of its own, with the honeycombs and air at the top and the right half left to touch buttons. Switch it back to the top screen on the Game page.
- An analog camera on the C-Stick (New 3DS): Free orbits and tilts the camera about Banjo (after Banjo Re-Tooie's), Turn turns it as far as the stick is pushed (after the Scurvy Dog port's), and Off leaves the C buttons. Either way the C-Stick aims in first person, and the invert rows turn the camera and the aim the other way.
- Aiming without the springy crosshair: in Egg Aim the stick turns the view (on the ground), moves the crosshair (the Saucer of Peril, the Code Chamber) or steers (flying, swimming), and the crosshair stays where a shot leaves it.
- Gyro aim: turn the console to aim, in first person, in Egg Aim and with the Breegull Blaster (200% by default).
- Breegull Blaster controls: Strafe (the default) walks and strafes with the Circle Pad while the C-Stick turns and looks. Original keeps the game's.
- In 3D, the Breegull Blaster's gun sits at a depth of its own (Gun convergence on the 3D page), the crosshair at the depth of what it's aimed at, and Aiming eye lines up the crosshair, Kazooie and her eggs in the eye you choose.
- Rare's French, German and Spanish text, big gold lettering and accents included, read from your own European ROM: the Language row on the Mods page.
- On the Mods page: Warp to (Spiral Mountain, the Isle o' Hags or a world's entrance), the Talon Trot toggle, Quiet Talon Trot, infinite eggs, feathers, Glowbos and ice keys, all moves learned, the Stop 'n' Swop eggs, and each of the Code Chamber's Cheato codes.
- On the Game page: Text speed for the dialogue boxes, Draw distance and Level cut-off, which trade distant scenery for speed, a performance monitor, and how much goes in the log.
- Remap any button, add up to two buttons on the touch screen, and set each screen's brightness.
- Holding SELECT saves a screenshot of both eyes and the touch screen. HOME asks before quitting: X quits, B goes back to the game.
- START during the boot logos skips to the file select.
- Saves are the N64's own: an emulator's `.eep` save of the US game carries over.
- The CIA (installable with FBI's QR code) and the .3dsx, in a zip or on its own, under names that stay the same from build to build.

### Old 3DS / 2DS

- About 15-25 fps.
- The CIA holds the whole ROM in memory (extended memory mode: the console restarts when you quit). The .3dsx reads it from the SD card.
- Shorter distances to start with (Draw distance 60%, Level cut-off 6000), and the sound at Low priority.
- Invert 3rd-person camera turns the C buttons' camera the other way.
- Wireless and background services pause while the game runs.
- The Breegull Blaster turns and looks with the face buttons, with A and B on the D-pad and the touch screen.
