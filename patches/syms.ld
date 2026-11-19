/* Host functions the patches call, at dummy addresses that N64Recomp turns
   into calls by name (patches.toml's use_absolute_symbols). The host defines
   each as void name(uint8_t* rdram, recomp_context* ctx). */
osWritebackDCache_recomp = 0x8F000000;   /* the runtime's (patches.h) */
tooie_option = 0x8F000004;               /* the 3DS menu's game options (options.h) */
tooie_option_clear = 0x8F000008;
tooie_stereo_separation = 0x8F00000C;    /* the eyes' separation, for the view's widening (widescreen.c) */
tooie_eu_asset = 0x8F000010;             /* the European ROM's assets, for the Language row (language.c) */
tooie_eu_asset_copy = 0x8F000014;
