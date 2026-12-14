/* Host functions the patches call, at dummy addresses that N64Recomp turns
   into calls by name (patches.toml's use_absolute_symbols). The host defines
   each as void name(uint8_t* rdram, recomp_context* ctx). */
osWritebackDCache_recomp = 0x8F000000;   /* the runtime's (patches.h) */
tooie_option = 0x8F000004;               /* the 3DS menu's game options (options.h) */
tooie_option_clear = 0x8F000008;
tooie_stereo_separation = 0x8F00000C;    /* the eyes' separation, for the view's widening (widescreen.c) */
tooie_stereo_near_reach = 0x8F000034;    /* ... and how far near things come in from the sides */
tooie_eu_asset = 0x8F000010;             /* the European ROM's assets, for the Language row (language.c) */
tooie_eu_asset_copy = 0x8F000014;
tooie_hud_on_bottom = 0x8F000018;        /* the HUD row: the counters on the touch screen (hud_screen.c) */
recomp_error = 0x8F00001C;               /* a patch stops the game with a message (frame_lists.c) */
tooie_right_stick = 0x8F000020;          /* the C-Stick, for the analog camera (analog_camera.c) */
tooie_cstick_buttons = 0x8F000024;       /* whether the C-Stick presses C buttons (analog_camera.c) */
tooie_gyro = 0x8F000028;                 /* the console's turn and tilt, for aiming (the Gyro aim row) */
tooie_stop_n_swop_items = 0x8F000030;    /* what Banjo-Kazooie's save has of Stop 'n' Swop (stop_n_swop.c) */
tooie_shooter_buttons = 0x8F00002C;      /* the Breegull Blaster's controls on: an Old 3DS's buttons (aim_controls.c) */
