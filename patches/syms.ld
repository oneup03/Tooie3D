/* Host functions the patches call, at dummy addresses that N64Recomp turns
   into calls by name (patches.toml's use_absolute_symbols). The host defines
   each as void name(uint8_t* rdram, recomp_context* ctx). */
tooie_projection_id = 0x8F000000;   /* platform/3ds/recomp_api_3ds.cpp */
