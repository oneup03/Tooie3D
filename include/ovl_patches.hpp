#ifndef TOOIE_OVL_PATCHES_HPP
#define TOOIE_OVL_PATCHES_HPP

#include <cstdint>

namespace tooie {
    void register_overlays();
    void register_patches();
    // The code section of the game's overlay `index` (1-based: the number
    // its syscall thunks carry), or -1 for an empty slot or a bad index.
    int overlay_section(uint32_t index);
    // Maps the code sections that are not overlays (boot, core1, core2) at
    // their own addresses, for calls through pointers into them.
    void load_static_sections();
}

#endif
